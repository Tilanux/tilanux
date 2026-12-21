// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deploy.h"
#include "Boot.h"

#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <sched.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/pidfd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
const Path volume = Path("/") / managementPath;
const Path metadata = volume / "metadata";
const Path esp = "/boot/efi";
const Path previous = metadata / "previous.json";
const Path active = metadata / "prepared.json";
const Path pending = metadata / "pending.json";
const Path lease = "/run/tilanux-recovery.lock";

uint64_t mountNumber(const Path &path)
{
    const Handle file(path, O_RDONLY | O_DIRECTORY);
    struct statx st{};
    require(!statx(file.fd, "", AT_EMPTY_PATH, STATX_MNT_ID, &st) && (st.stx_mask & STATX_MNT_ID)
            && !st.stx_uid && !(st.stx_mode & 0022), "Unsafe Recovery management directory");
    return st.stx_mnt_id;
}

void holdMount(const ResolvedLayout &layout, const std::string &association)
{
    // dpkg can unpack and configure in different invocations, or call several
    // scripts in one invocation. Pin both mounts until that exact process exits,
    // including errors and signals. Never take or release a user's mount.
    const pid_t dpkg = getppid();
    require(fs::equivalent(Path("/proc") / std::to_string(dpkg) / "exe", "/usr/bin/dpkg"),
            "Recovery package action requires dpkg");
    const Handle lock(lease, O_RDWR | O_CREAT, 0600);
    const auto identity = std::to_string(dpkg) + " ";
    if (flock(lock.fd, LOCK_EX | LOCK_NB)) {
        require(errno == EWOULDBLOCK, "Cannot lock Recovery");
        const auto owner = readFile(lease, 256);
        if (owner.starts_with(identity)) {
            require(owner == identity + std::to_string(mountNumber(volume)) + " " + std::to_string(mountNumber(esp)),
                    "Recovery or EFI mount replaced during dpkg transaction");
            return;
        }
        // dpkg released its database lock just before the prior lease closed.
        require(!flock(lock.fd, LOCK_EX), "Previous Recovery transaction did not finish");
    }
    require(mountNumber(volume) == mountNumber(volume.parent_path()) && fs::is_empty(volume),
            "Recovery management path occupied. Unmount Recovery before retrying.");
    const auto &part = layout[Role::Recovery];
    {
        const Handle unused(node(layout.disk(), part.number), O_RDONLY | O_EXCL);
        samePartition(layout.disk(), part, unused);
    }
    const Handle device(node(layout.disk(), part.number), O_RDONLY);
    samePartition(layout.disk(), part, device);
    const auto path = "/proc/self/fd/" + std::to_string(device.fd);
    constexpr auto flags = MS_NODEV | MS_NOEXEC | MS_NOSUID;
    // Do not expose the noload probe to dpkg or to readers of its mount
    // point. Only the verified writable mount belongs in their namespace.
    const pid_t inspector = fork();
    require(inspector >= 0, "Cannot start Recovery inspection");
    if (!inspector) {
        try {
            require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr),
                    "Cannot isolate Recovery inspection");
            require(!mount(path.c_str(), volume.c_str(), "ext4", flags | MS_RDONLY, "noload"), "Cannot inspect Recovery");
            struct stat dev{}, dir{};
            require(!fstat(device.fd, &dev) && !stat(volume.c_str(), &dir) && dir.st_dev == dev.st_rdev
                    && dir.st_ino == 2 && readFile(metadata / "installation-association.json", 8192) == association,
                    "Wrong Recovery volume");
            require(!umount(volume.c_str()), "Recovery inspection still in use");
            _exit(0);
        } catch (const std::exception &error) {
            std::cerr << "Recovery inspection: " << error.what() << '\n';
            _exit(1);
        }
    }
    int status = 0;
    pid_t result;
    do { result = waitpid(inspector, &status, 0); } while (result < 0 && errno == EINTR);
    require(result == inspector && WIFEXITED(status) && WEXITSTATUS(status) == 0, "Cannot verify Recovery association");
    require(mountNumber(volume) == mountNumber(volume.parent_path()) && fs::is_empty(volume),
            "Recovery mount point changed during inspection");
    samePartition(layout.disk(), part, device);
    require(!mount(path.c_str(), volume.c_str(), "ext4", flags, nullptr), "Cannot mount Recovery for dpkg");
    try {
        const MountedRole pinned(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
        const auto id = mountNumber(volume);
        const auto owner = identity + std::to_string(id) + " " + std::to_string(mountNumber(esp));
        require(!ftruncate(lock.fd, 0) && write(lock.fd, owner.data(), owner.size()) == ssize_t(owner.size()),
                "Cannot register Recovery mount");
        const int root = pinned.directory(0);
        const int efi = boot.directory(0);
        const int process = pidfd_open(dpkg, 0);
        require(process >= 0 && getppid() == dpkg, "dpkg exited during preflight");
        const auto child = fork();
        if (!child) {
            // In particular do not inherit the apt progress pipe, a terminal,
            // package descriptors or launcher locks.
            for (int fd = 0; fd <= process; ++fd)
                if (fd != root && fd != efi && fd != lock.fd && fd != process)
                    close(fd);
            close_range(static_cast<unsigned>(process) + 1, ~0U, 0);
            pollfd wait{process, POLLIN, 0};
            int result;
            do { result = poll(&wait, 1, -1); } while (result < 0 && errno == EINTR);
            if (result == 1 && (wait.revents & POLLIN)) {
                struct statx st{};
                if (!statx(AT_FDCWD, volume.c_str(), AT_SYMLINK_NOFOLLOW, STATX_MNT_ID, &st) && st.stx_mnt_id == id) {
                    close(root);
                    _exit(umount(volume.c_str()) ? 1 : 0);
                }
            }
            _exit(1);
        }
        close(process);
        require(child > 0, "Cannot pin Recovery during dpkg");
    } catch (...) {
        umount(volume.c_str());
        throw;
    }
}

void checkDirectories(const Image &image)
{
    const auto id = mountNumber(volume);
    for (const auto &path : {metadata, volume / "images", volume / "packages", volume / "images" / image.id,
                            volume / "packages" / image.id}) {
        if (fs::symlink_status(path).type() != fs::file_type::not_found)
            require(mountNumber(path) == id, "Unexpected nested Recovery mount");
    }
    const auto payload = volume / "packages" / image.id;
    if (!fs::exists(payload))
        return;
    for (const auto &item : fs::directory_iterator(payload)) {
        auto name = item.path().filename();
        if (name.extension() == ".dpkg-new" || name.extension() == ".dpkg-tmp")
            name = name.stem();
        require(!item.is_symlink() && item.is_regular_file()
                && (name == "stock.kernel" || name == "recovery.initramfs" || name == "recovery.binding"
                    || name == "image-manifest.json" || name == "recovery.squashfs"),
                "Unexpected file in Recovery package directory");
    }
}

enum class Retirement { Package, Residual };

void allowRetirement(const Image &current, const Image &prior, const ResolvedLayout &layout, Retirement mode)
{
    require(prior.id != current.id && parse(readFile(previous, 8192)) == prior.metadata && !fs::exists(pending)
            && parse(readFile(Path("/") / selectionPath, 8192)) == current.metadata,
            "Cannot remove active or required Recovery. Boot the replacement first.");
    current.checkPackage("/", true);
    current.checkBoot(volume, esp, layout[Role::Recovery]);
    current.requireReady(volume, layout[Role::Recovery]);
    require(fs::equivalent(volume / "images" / current.id / "recovery.squashfs",
                           volume / "packages" / current.id / "recovery.squashfs"), "Active image is detached");
    const auto coordinator = run({"/usr/bin/dpkg-query", "-W", "-f=${db:Status-Status} ${Version} ${Architecture}",
                                  "tilanux-recovery"});
    const auto version = " " + current.version + " amd64";
    // Residuals are reconciled by the coordinator's own postinst. dpkg
    // cannot mark that package installed until the script has returned.
    require(coordinator == "installed" + version || (mode == Retirement::Residual
            && (coordinator == "half-configured" + version || coordinator == "unpacked" + version)),
            "Incomplete Recovery coordinator: " + coordinator);
    const auto backing = volume / "images" / prior.id / "recovery.squashfs";
    require(!fs::exists(variables / "LoaderEntryOneShot-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f")
            && !fs::exists(variables / "LoaderEntryDefault-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f")
            && (!fs::exists(backing) || run({"/usr/sbin/losetup", "-j", backing}).empty()),
            "Previous Recovery may still be referenced");
    for (const auto &file : fs::directory_iterator(esp / "loader/entries"))
        if (file.path() != prior.entry(esp) && file.path().extension() == ".conf")
            require(readFile(file.path(), 16384).find(prior.id) == std::string::npos, "Referenced Recovery entry");
}

void retire(const Image &current, const Image &prior, const ResolvedLayout &layout, Retirement mode)
{
    const MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    const auto payload = volume / "packages" / prior.id;
    const auto runtime = volume / "images" / prior.id;
    const auto files = esp / "EFI/Tilanux" / prior.id;
    const auto &part = layout[Role::Recovery];
    const auto removing = metadata / "retiring.json";
    if (!fs::exists(removing)) {
        prior.checkBoot(volume, esp, part);
        if (mode == Retirement::Residual) {
            require(!fs::exists("/var/lib/dpkg/info/" + prior.package + ".list")
                    && parse(readFile(payload / "image-manifest.json", 8192)) == prior.metadata
                    && fs::equivalent(payload / "recovery.squashfs", runtime / "recovery.squashfs")
                    && readFile(payload / "recovery.binding", 512) == prior.id + " " + prior.abi + " "
                       + std::to_string(prior.runtime.size) + " " + prior.runtime.hash + "\n",
                    "Unverified residual Recovery package");
            prior.kernel.check(payload / "stock.kernel");
            prior.initramfs.check(payload / "recovery.initramfs");
        }
        publish(removing, prior.metadata.dump() + "\n");
    }
    require(parse(readFile(removing, 8192)) == prior.metadata, "Unexpected Recovery retirement");
    boot.verify(0);
    // The former entry remains usable until the ready candidate's final
    // menu title has been published and read back.
    publishEntry(boot, current.entry(esp), recoveryEntry(current.id, part));
    if (fs::exists(prior.entry(esp))) {
        require(readFile(prior.entry(esp), 8192) == recoveryEntry(prior.id, part), "Unowned Recovery entry");
        fs::remove(prior.entry(esp));
        flush(esp / "loader/entries");
    }
    fs::remove(files / "recovery-linux");
    fs::remove(files / "recovery-initrd");
    fs::remove(files);
    require(!syncfs(boot.directory(0)), "Cannot flush Recovery retirement");
    recovery.verify(0);
    if (mode == Retirement::Residual) {
        for (auto file : {"stock.kernel", "recovery.initramfs", "recovery.binding", "recovery.squashfs", "image-manifest.json"})
            fs::remove(payload / file);
        fs::remove(payload);
    }
    require(!fs::exists(payload), "Old Recovery files are still package-owned");
    for (auto file : {"ready.json", "recovery.squashfs", "image-manifest.json"})
        fs::remove(runtime / file);
    fs::remove(runtime);
    require(!syncfs(recovery.directory(0)), "Cannot flush retired Recovery");
    fs::remove(previous);
    fs::remove(removing);
    flush(metadata);
}
} // namespace

void packageAction(const std::string &action, const Image &image, const ResolvedLayout &layout,
                   const std::string &association)
{
    verifyTrust();
    MountedRole(layout, Role::Data, "/home").verify(0);
    require(readFile("/home/.tilanux/installation-association.json", 8192) == association, "Data association changed");
    holdMount(layout, association);
    MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    require(readFile(metadata / "installation-association.json", 8192) == association
            && parse(readFile(metadata / "transaction.json", 16384)).at("stage") == "complete",
            "Wrong or incomplete installation");
    checkDirectories(image);
    const Image current(parse(readFile(active, 8192)));
    const auto &part = layout[Role::Recovery];
    require(mountNumber(esp / "EFI/Tilanux") == mountNumber(esp)
            && mountNumber(esp / "loader/entries") == mountNumber(esp), "Nested EFI mount");
    if (action == "remove" || action == "removed") {
        allowRetirement(current, image, layout, Retirement::Package);
        if (action == "remove") {
            image.checkPackage("/", false);
            image.checkBoot(volume, esp, part);
        } else {
            retire(current, image, layout, Retirement::Package);
        }
        return;
    }
    require(action == "unpack" || action == "prepare" || action == "activate", "Unknown package action");
    const auto selected = parse(readFile(Path("/") / selectionPath, 8192));
    require(selected == current.metadata || (action == "activate" && fs::exists(pending)
            && parse(readFile(pending, 8192)) == image.metadata), "Installed Recovery selection mismatch");
    if (fs::exists(pending))
        require(parse(readFile(pending, 8192)) == image.metadata, "A different Recovery update is pending");
    checkRetention(volume, esp, part, image.id);
    if (image.id == current.id) {
        require(image.metadata == current.metadata, "Cannot replace an immutable Recovery version");
        current.checkBoot(volume, esp, part);
    } else {
        require(std::stoull(image.version) > std::stoull(current.version), "Stale Recovery version");
        current.checkPackage("/", true);
    }
    if (action == "unpack") {
        recovery.verify(GiB + image.unpackBytes());
        boot.verify(256 * MiB + MiB + (image.id == current.id ? 0 : image.kernel.size + image.initramfs.size));
        publish(pending, image.metadata.dump() + "\n");
    } else if (action == "prepare") {
        prepareImage(image, layout, "/");
        if (image.id == current.id) {
            // A repeat unpack only restored the package-owned link. The
            // current selection and its independent boot evidence stay put.
            require(fs::remove(pending), "Cannot close same-version Recovery staging");
            flush(metadata);
        }
    } else {
        activateImage(image, layout, "/");
        if (fs::exists(previous)) {
            const Image prior(parse(readFile(previous, 8192)));
            if (fs::exists("/var/lib/dpkg/info/" + prior.package + ".list")) {
                std::cout << "After booting the new Recovery, retire the previous image with apt remove "
                          << prior.package << '\n';
            } else if (fs::exists(volume / "images" / image.id / "ready.json")) {
                checkDirectories(prior);
                allowRetirement(image, prior, layout, Retirement::Residual);
                retire(image, prior, layout, Retirement::Residual);
            }
        }
    }
}
} // namespace tilanux::installation
