// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deployment.h"
#include "Layout.h"

#include <array>
#include <blkid/blkid.h>
#include <memory>
#include <sys/sysmacros.h>
#include <charconv>
#include <chrono>
#include <fcntl.h>
#include <iostream>
#include <pwd.h>
#include <sched.h>
#include <set>
#include <strings.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/utsname.h>
#include <thread>
#include <unistd.h>

namespace tilanux::deployment {
namespace {
const Path source = "/run/tilanux/source";
const Path pool = "/sysroot";
const Path esp = "/run/tilanux/esp";
const Path recovery = "/run/tilanux/recovery";
const Path state = pool / "ostree/tilanux";
const Path entries = esp / "loader/entries";
const Path images = esp / "EFI/Tilanux";

struct Lock {
    int fd = open("/run/tilanux/deployment.lock", O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    ~Lock() { if (fd >= 0) close(fd); }
};

uint64_t sequence(const Path &file)
{
    const auto value = line(file);
    uint64_t n = 0;
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, n);
    require(result.ec == std::errc{} && result.ptr == end && n && n <= 9007199254740991ULL, "bad sequence");
    return n;
}

void capacity(const Path &mountpoint, uint64_t bytes)
{
    require(fs::space(mountpoint).available >= bytes, "insufficient capacity on " + mountpoint.string());
}

void filesystem(const Path &path, long type)
{
    struct statfs info {};
    struct stat child {}, parent {};
    require(fs::canonical(path) == path && statfs(path.c_str(), &info) == 0 && info.f_type == type
            && !stat(path.c_str(), &child) && !stat(path.parent_path().c_str(), &parent)
            && child.st_dev != parent.st_dev, "invalid mount " + path.string());
    // Firmware distinguishes FAT variants by data cluster count. A forced
    // FAT32 BPB on a smaller volume can mount on Linux yet fail in UEFI.
    if (type == 0x4d44)
        require(info.f_blocks >= 65525, "ESP below FAT32 cluster minimum");
}

void install(const Path &from, const Path &to, const Artifact &artifact)
{
    if (fs::exists(to)) {
        artifact.check(to);
        return;
    }
    const Path temporary = to.string() + ".new";
    require(fs::copy_file(from, temporary), "copy " + from.string());
    flush(temporary);
    artifact.check(temporary);
    require(!renameat2(AT_FDCWD, temporary.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE),
            "publish " + to.string());
    flush(to.parent_path());
    artifact.check(to);
}

// The running recovery commit selects its own immutable import set.
void retainOffline(const Release &release)
{
    const auto parent = recovery / "ostree/tilanux";
    const auto staging = parent / (release.recovery + ".pending");
    const auto final = parent / release.recovery;
    require(fs::create_directory(staging), "unfinished offline import");
    publish(staging / "release.json", release.manifest, false);
    publish(staging / "release.sig", release.signature, false);
    install(source / "installed.efi", staging / "installed.efi", release.system);
    install(source / "recovery.efi", staging / "recovery.efi", release.rescue);
    install(source / "manager.efi", staging / "manager.efi", release.manager);
    install(source / "recovery.runtime", staging / "recovery.runtime", release.runtime);
    install(source / "system.full", staging / "system.full", release.payload);
    const auto retained = verify(staging, 0, {});
    require(retained.manifest == release.manifest, "offline release changed");
    flush(staging);
    require(!renameat2(AT_FDCWD, staging.c_str(), AT_FDCWD, final.c_str(), RENAME_NOREPLACE),
            "publish offline release");
    flush(parent);
    std::cout << "Offline release durable " << release.id << std::endl;
}

void inspectOffline()
{
    const auto commit = line("/run/tilanux/commit");
    require(checksum(commit), "invalid recovery commit");
    const auto directory = state / commit;
    require(fs::canonical(directory) == directory, "invalid recovery directory");
    const auto release = verify(directory, 0, {});
    require(release.recovery == commit && release.sequence == sequence("/usr/lib/tilanux/sequence"),
            "offline release incompatible with running recovery");
    release.identity.check("/usr/lib/tilanux/release.json");
    release.checkOffline(directory);
    std::cout << "Offline release verified " << release.id << " " << release.commit << std::endl;
}

void initialize(const Path &root)
{
    require(!fs::exists(root / "ostree"), "already initialized");
    run({"/usr/bin/ostree", "admin", "init-fs", "--modern", root});
    run({"/usr/bin/ostree", "admin", "stateroot-init", "--sysroot=" + root.string(), "tilanux"});
    const auto repo = "--repo=" + root.string() + "/ostree/repo";
    for (const auto &key : {"ex-integrity.composefs", "ex-integrity.fsverity", "sysroot.bootloader"})
        run({"/usr/bin/ostree", repo, "config", "set", key, std::string_view(key) == "sysroot.bootloader" ? "none" : "yes"});
    fs::create_directory(root / "ostree/tilanux");
    fs::permissions(root / "ostree/tilanux", fs::perms::owner_all);
}

void deploy(const Path &root, const Path &bundle, const Release &release, bool live, bool reinstall = false)
{
    const auto repo = "--repo=" + root.string() + "/ostree/repo";
    const auto &commit = root == recovery ? release.recovery : release.commit;
    if (live && !release.delta.empty()) {
        run({"/usr/bin/ostree", repo, "static-delta", "apply-offline", bundle});
    } else {
        const Path archive = "/run/tilanux/archive";
        fs::create_directory(archive);
        run({"/usr/bin/mount", "-t", "erofs", "-o", "ro,loop,nosuid,nodev,noexec", bundle, archive});
        run({"/usr/bin/ostree", repo, "pull-local", "--untrusted", archive, commit});
        run({"/usr/bin/umount", archive});
    }
    run({"/usr/bin/ostree", repo, "sign", "--verify", "--keys-file=/usr/lib/tilanux/commit.pub", commit});
    run({"/usr/bin/ostree", repo, "fsck", "--quiet"});
    const auto base = root / "ostree";
    const auto deployments = base / "deploy/tilanux/deploy";
    std::set<Path> before;
    if (reinstall) {
        require(fs::canonical(deployments) == deployments, "Invalid deployment directory");
        for (const auto &item : fs::directory_iterator(deployments))
            before.insert(item.path());
    }
    Path instance = Path("deploy/tilanux/deploy") / (commit + ".0");
    const auto locator = base / ("tilanux-" + commit);
    if (reinstall || !fs::is_symlink(locator)) {
        run({"/usr/bin/ostree", "admin", "deploy", live ? "--sysroot=/" : "--sysroot=" + root.string(),
             "--os=tilanux", "--retain", commit});
        if (reinstall) {
            std::optional<Path> created;
            for (const auto &item : fs::directory_iterator(deployments)) {
                if (before.contains(item.path()) || item.path().stem() != commit || !item.is_directory())
                    continue;
                const auto serial = item.path().extension().string();
                require(!created && !item.is_symlink() && serial.size() > 1
                        && serial.find_first_not_of("0123456789", 1) == std::string::npos, "Invalid reinstall instance");
                created = item.path().lexically_relative(base);
            }
            require(created.has_value(), "No new deployment instance");
            instance = *created;
        }
    }
    require(fs::is_regular_file(base / instance / ".ostree.cfs"), "missing deployment");
    const auto deployment = base / instance;
    const auto lib = deployment / "usr/lib/tilanux";
    release.identity.check(lib / "release.json");
    release.modules.check(lib / "modules");
    require(sequence(lib / "sequence") == release.sequence && line(lib / "abi") == release.abi,
            "deployment release or kernel mismatch");
    // Account databases are carried between bootable versions. A release
    // changing service IDs needs an explicit migration before activation.
    if (live) {
        for (const auto &file : {"passwd", "group", "shadow", "gshadow"})
            require(digest(deployment / "usr/etc" / file) == digest(Path("/usr/etc") / file),
                    "system account defaults changed");
    }
    flush(base);
    if (reinstall || !fs::is_symlink(locator)) {
        const auto pending = locator.string() + ".pending";
        fs::create_symlink(instance, pending);
        fs::rename(pending, locator);
        flush(base);
    }
    require(fs::canonical(locator) == deployment, "invalid retained deployment");
    std::cout << "Deployment durable " << commit << std::endl;
}

std::string name(uint64_t version)
{
    return "tilanux-" + std::to_string(version);
}

void recordImage(const std::string &id, const Artifact &artifact)
{
    publish(state / (id + ".size"), std::to_string(artifact.size));
    publish(state / (id + ".sha256"), artifact.hash);
}

void verifyImage(const std::string &id)
{
    require(id.starts_with("tilanux-") && id.find_first_not_of("tilanux-recovery0123456789") == std::string::npos,
            "invalid startup entry");
    const Artifact image{sequence(state / (id + ".size")), line(state / (id + ".sha256"))};
    require(image.size <= (1ULL << 30) && checksum(image.hash), "invalid startup record");
    image.check(images / (id + ".efi"));
}

void entry(const std::string &id, uint64_t version)
{
    const auto body = "title Tilanux " + (version ? std::to_string(version) : "Recovery")
        + "\nsort-key tilanux\nversion " + std::to_string(version) + "\nefi /EFI/Tilanux/" + id + ".efi\n";
    publish(entries / (id + (version ? "+2.conf" : ".conf")), body, false);
    std::cout << "Entry durable " << id << std::endl;
}

Volumes mountedVolumes(bool external = false)
{
    struct stat device {};
    require(!stat(esp.c_str(), &device), "ESP unavailable");
    std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)> probe(
        blkid_new_probe_from_filename(("/dev/block/" + std::to_string(major(device.st_dev)) + ":"
                                       + std::to_string(minor(device.st_dev))).c_str()), blkid_free_probe);
    const char *uuid = nullptr;
    require(probe && !blkid_probe_enable_partitions(probe.get(), 1)
            && !blkid_probe_set_partitions_flags(probe.get(), BLKID_PARTS_ENTRY_DETAILS)
            && !blkid_do_safeprobe(probe.get())
            && !blkid_probe_lookup_value(probe.get(), "PART_ENTRY_UUID", &uuid, nullptr) && uuid,
            "GPT ESP identity");
    auto disk = discover(uuid);
    if (external)
        require(disk.pool.empty() && !disk.recovery.empty(), "expected dedicated recovery medium");
    for (const auto &[path, node] : std::array<std::pair<Path, std::string>, 3>{
             {{esp, disk.esp}, {pool, disk.pool}, {recovery, disk.recovery}}}) {
        if (external && path == pool)
            continue;
        struct stat mounted {}, block {};
        require(!stat(path.c_str(), &mounted) && !stat(node.c_str(), &block)
                && S_ISBLK(block.st_mode) && mounted.st_dev == block.st_rdev, "wrong partition role");
    }
    return disk;
}

void registerManager(const Volumes &disk, const std::string &file, bool ownedFallback)
{
    if (access("/sys/firmware/efi/efivars", W_OK) != 0) {
        require(ownedFallback, "firmware entry unavailable and fallback occupied");
        std::cerr << "Firmware registration unavailable, removable path requires boot verification\n";
        return;
    }
    run({"/usr/bin/efibootmgr", "--create", "--disk", disk.disk, "--part", std::to_string(disk.partition),
         "--label", file == "manager.efi" ? "Tilanux" : "Tilanux " + file.substr(8, 12), "--loader", "\\EFI\\Tilanux\\" + file});
}

// A trial may have reached the pool but not the final FAT rename. Only
// republish after reauthenticating the identical release and its closure.
bool resumeTrial(const Release &release)
{
    if (!fs::exists(state / "trial"))
        return false;
    const auto id = name(release.sequence);
    require(sequence(state / "trial") == release.sequence
            && (!fs::exists(state / id) || line(state / id) == release.commit), "different trial in progress");
    for (const auto &suffix : {".conf", "+2.conf", "+1-1.conf", "+0-2.conf"}) {
        if (fs::exists(entries / (id + suffix))) {
            require(std::string_view(suffix) == "+2.conf", "trial already attempted");
            verifyImage(id);
            return true;
        }
    }
    fs::remove(entries / (id + "+2.conf.pending"));
    fs::remove(images / (id + ".efi.new"));
    fs::remove(images / ("manager-" + release.manager.hash + ".efi.new"));
    for (const auto &suffix : {"", ".size", ".sha256", ".manager.size", ".manager.sha256", ".manager-change"})
        fs::remove(state / (id + suffix + ".pending"));
    return false;
}

void stage(bool fresh, const std::string &identity = {})
{
    const auto current = fresh ? 0 : sequence(state / "accepted");
    if (!fresh)
        require(!fs::exists("/sys/firmware/efi/efivars/LoaderEntryDefault-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f"),
                "restore automatic startup before staging");
    const auto base = fresh ? std::string{} : line("/run/tilanux/commit");
    if (!fresh)
        require(line(state / name(current)) == base, "not on accepted deployment");
    const auto release = verify(source, fresh ? 0 : sequence(state / "highest"), base);
    const auto id = name(release.sequence);
    const auto bundle = source / (release.delta.empty() ? "system.full" : release.delta);
    release.payload.check(bundle);
    release.system.check(source / "installed.efi");
    release.manager.check(source / "manager.efi");
    if (!fresh && resumeTrial(release))
        return;
    const auto required = requiredSpace(release, fresh);
    capacity(pool, required.pool);
    capacity(esp, required.esp);
    if (fresh) {
        filesystem(recovery, 0xef53);
        capacity(recovery, required.recovery);
        release.runtime.check(source / "recovery.runtime");
        release.rescue.check(source / "recovery.efi");
        require(!fs::exists(esp / "loader/loader.conf") && !fs::exists(images), "existing boot policy");
        mountedVolumes();
        initialize(recovery);
        initialize(pool);
        if (!identity.empty())
            publish(state / "disk", identity, false);
        fs::create_directories(entries);
        fs::create_directories(images);
        fs::create_directories(esp / "EFI/BOOT");
        publish(esp / "loader/loader.conf", "editor no\ndefault tilanux-*\ntimeout 0\n", false);
        const auto rescue = "tilanux-recovery-" + std::to_string(release.sequence);
        deploy(recovery, source / "recovery.runtime", release, false);
        retainOffline(release);
        capacity(recovery, release.offlineBytes() + release.recoveryBytes + (1ULL << 30));
        install(source / "recovery.efi", images / (rescue + ".efi"), release.rescue);
        install(source / "manager.efi", images / "manager.efi", release.manager);
        recordImage(rescue, release.rescue);
        entry(rescue, 0);
        publish(state / "recovery", rescue, false);
        const auto fallback = esp / "EFI/BOOT/BOOTX64.EFI";
        const bool ownedFallback = !fs::exists(fallback);
        if (ownedFallback)
            install(source / "manager.efi", fallback, release.manager);
        registerManager(mountedVolumes(), "manager.efi", ownedFallback);
        publish(state / "initial-manager", release.manager.hash, false);
    }
    const auto original = line(state / "initial-manager");
    const auto previous = name(current) + ".manager";
    const auto previousManager = fresh ? original : line(state / (previous + ".sha256"));
    require(checksum(original) && checksum(previousManager), "invalid boot manager state");
    const auto previousPath = previousManager == original ? "manager.efi" : "manager-" + previousManager + ".efi";
    const auto previousSize = fresh ? release.manager.size : sequence(state / (previous + ".size"));
    Artifact{previousSize, previousManager}.check(images / previousPath);
    require(fs::exists(entries / (line(state / "recovery") + ".conf")), "recovery unavailable");
    verifyImage(line(state / "recovery"));
    if (!fresh)
        verifyImage(name(current));
    fs::remove(state / "trial.pending");
    publish(state / "trial", std::to_string(release.sequence));
    publish(state / id, release.commit);
    deploy(pool, bundle, release, !fresh);
    recordImage(id, release.system);
    install(source / "installed.efi", images / (id + ".efi"), release.system);
    std::cout << "UKI durable " << id << std::endl;
    recordImage(id + ".manager", release.manager);
    if (previousManager != release.manager.hash) {
        // Keep every earlier firmware path intact, including a foreign
        // removable path. Publish the counted trial only after registration.
        const auto file = release.manager.hash == original ? "manager.efi" : "manager-" + release.manager.hash + ".efi";
        const auto disk = discover(variable("LoaderDevicePartUUID"));
        install(source / "manager.efi", images / file, release.manager);
        std::cout << "Manager durable " << file << std::endl;
        registerManager(disk, file, false);
        publish(state / (id + ".manager-change"), file);
        std::cout << "Firmware registered " << file << std::endl;
    }
    capacity(esp, 16ULL << 20);
    entry(id, release.sequence);
}

bool graphical()
{
    const auto user = getpwnam("tilanux-greeter");
    require(user, "missing greeter identity");
    const Path presented = "/run/user/" + std::to_string(user->pw_uid) + "/tilanux-greeter-presented";
    struct stat marker {};
    if (lstat(presented.c_str(), &marker) != 0)
        return false;
    require(S_ISREG(marker.st_mode) && marker.st_uid == user->pw_uid && marker.st_size <= 16,
            "invalid login presentation");
    const auto pid = line(presented);
    require(pid.find_first_not_of("0123456789") == std::string::npos, "invalid greeter process");
    const auto dir = Path("/proc") / pid;
    struct stat info {};
    if (stat(dir.c_str(), &info) || info.st_uid != user->pw_uid)
        return false;
    std::error_code error;
    if (fs::read_symlink(dir / "exe", error) != "/usr/bin/tilanux-compositor")
        return false;
    for (const auto &fd : fs::directory_iterator(dir / "fd", error)) {
        if (!fs::read_symlink(fd, error).string().starts_with("/dev/dri/card"))
            continue;
        for (const auto &connector : fs::directory_iterator("/sys/class/drm")) {
            if (fs::exists(connector.path() / "enabled") && line(connector.path() / "enabled") == "enabled")
                return true;
        }
    }
    return false;
}

void health()
{
    const auto version = sequence("/usr/lib/tilanux/sequence");
    const auto id = name(version);
    const auto commit = line("/run/tilanux/commit");
    struct utsname kernel {};
    require(line(state / id) == commit && variable("LoaderEntrySelected") == id + ".conf"
            && !uname(&kernel) && line("/usr/lib/tilanux/abi") == kernel.release
            && fs::exists(Path("/usr/lib/modules") / kernel.release / "modules.dep")
            && fs::equivalent("/var", pool / "ostree/deploy/tilanux/var")
            && fs::equivalent("/etc", pool / "ostree/deploy/tilanux/deploy" / line("/run/tilanux/instance") / "etc")
            && line("/var/lib/tilanux/schema") == "1", "incompatible boot state");
    verifyImage(id);
    run({"/usr/bin/ostree", "admin", "status"});
    require(graphical(), "greeter exited before assessment");
    for (const auto &unit : {"tilanux-dm", "systemd-logind", "dbus", "NetworkManager", "accounts-daemon"}) {
        try {
            run({"/usr/bin/systemctl", "is-active", unit});
        } catch (const std::exception &error) {
            throw std::runtime_error(std::string("required unit ") + unit + ": " + error.what());
        }
    }
    if (fs::exists(state / "trial")) {
        const auto trial = sequence(state / "trial");
        if (trial == version) {
            if (fs::exists(state / (id + ".manager-change"))) {
                const auto file = line(state / (id + ".manager-change"));
                const auto expected = "\\EFI\\Tilanux\\" + file;
                const auto loaded = variable("LoaderImageIdentifier");
                std::cout << "Manager selected " << loaded << std::endl;
                require(file.find_first_of("/\\") == std::string::npos
                        && !strcasecmp(loaded.c_str(), expected.c_str()), "firmware ignored manager change");
                Artifact{sequence(state / (id + ".manager.size")), line(state / (id + ".manager.sha256"))}
                    .check(images / file);
            }
            if (!fs::exists(entries / (id + ".conf")))
                run({"/usr/lib/systemd/systemd-bless-boot", "--path=" + esp.string(), "good"});
            flush(entries);
            require(fs::exists(entries / (id + ".conf")), "trial not blessed");
            std::cout << "Entry blessed " << id << std::endl;
            if (fs::exists(state / "accepted") && sequence(state / "accepted") != version)
                publish(state / "previous", line(state / "accepted"));
            publish(state / "highest", std::to_string(version));
            publish(state / "accepted", std::to_string(version));
            fs::remove(state / "trial");
        } else if (fs::exists(entries / (name(trial) + "+0-2.conf"))) {
            publish(state / "failure", name(trial) + " attempts exhausted");
            fs::remove(state / "trial");
            std::cout << "Fallback " << line(state / "failure") << std::endl;
        }
        flush(state);
    }
    if (fs::exists("/run/tilanux/counted")) {
        require(line("/run/tilanux/counted") == id && sequence(state / "accepted") == version,
                "counted entry still unaccepted");
        fs::remove("/run/tilanux/counted");
    }
    std::cout << "Healthy " << id << " " << commit << std::endl;
}
} // namespace

void selectStartup(bool previous)
{
    require(!fs::exists(state / "trial"), "Startup trial pending");
    const auto target = previous ? name(sequence(state / "previous")) : std::string();
    if (previous) {
        verifyImage(target);
        require(fs::is_regular_file(entries / (target + ".conf")), "Previous startup unavailable");
    }
    run({"/usr/bin/bootctl", "--esp-path=" + esp.string(), previous ? "set-oneshot" : "set-default",
         previous ? target + ".conf" : ""});
    if (previous)
        require(variable("LoaderEntryOneShot") == target + ".conf", "Startup selection failed");
}

void installSystem(const Release &release, const std::string &identity, bool fresh, bool eraseSystem)
{
    filesystem(esp, 0x4d44);
    filesystem(pool, 0xef53);
    filesystem(recovery, 0xef53);
    const auto target = mountedVolumes();
    if (fresh) {
        stage(true, identity);
    } else {
        const auto required = requiredSpace(release, false);
        capacity(pool, required.pool);
        capacity(esp, required.esp);
        const auto id = name(release.sequence);
        const auto rescue = "tilanux-recovery-" + std::to_string(release.sequence);
        if (eraseSystem) {
            initialize(pool);
            publish(state / "disk", identity, false);
        } else {
            require(line(state / "disk") == identity && !fs::exists(state / "trial")
                    && sequence(state / "highest") <= release.sequence, "Incompatible reinstall");
            const auto old = name(sequence(state / "accepted"));
            if (old == id)
                require(line(state / id) == release.commit, "Release identity conflict");
        }
        // Keep the last recovery and its entry intact during replacement.
        const auto retained = recovery / "ostree/tilanux" / release.recovery;
        if (!fs::exists(retained)) {
            capacity(recovery, release.recoveryBytes + release.offlineBytes() + (1ULL << 30));
            deploy(recovery, source / "recovery.runtime", release, false);
            retainOffline(release);
        }
        require(fs::canonical(retained) == retained && verify(retained, 0, {}).manifest == release.manifest,
                "Incompatible local recovery");
        release.checkOffline(retained);
        install(source / "recovery.efi", images / (rescue + ".efi"), release.rescue);
        if (!fs::exists(entries / (rescue + ".conf")))
            entry(rescue, 0);
        recordImage(rescue, release.rescue);
        publish(state / "recovery", rescue);

        const auto manager = eraseSystem ? release.manager.hash : line(state / "initial-manager");
        const auto file = release.manager.hash == manager ? "manager.efi" : "manager-" + release.manager.hash + ".efi";
        install(source / "manager.efi", images / file, release.manager);
        if (eraseSystem)
            publish(state / "initial-manager", manager, false);
        recordImage(id + ".manager", release.manager);
        if (file != "manager.efi") {
            registerManager(target, file, false);
            publish(state / (id + ".manager-change"), file);
        }
        install(source / "installed.efi", images / (id + ".efi"), release.system);
        deploy(pool, source / "system.full", release, false, !eraseSystem);
        recordImage(id, release.system);
        publish(state / id, release.commit);
        publish(state / "trial", std::to_string(release.sequence));
        const auto existing = entries / (id + ".conf");
        if (fs::exists(existing)) {
            const auto counted = entries / (id + "+2.conf");
            require(!renameat2(AT_FDCWD, existing.c_str(), AT_FDCWD, counted.c_str(), RENAME_NOREPLACE),
                    "Cannot publish reinstall trial");
            flush(entries);
        } else {
            entry(id, release.sequence);
        }
    }
    require(verify(source, 0, {}).manifest == release.manifest && line(state / "disk") == identity
            && sequence(state / "trial") == release.sequence, "Installation state changed");
    verifyImage(name(release.sequence));
    verifyImage(line(state / "recovery"));
    require(fs::exists(entries / (name(release.sequence) + "+2.conf"))
            && fs::exists(entries / (line(state / "recovery") + ".conf")), "Boot routes unavailable");
    mountedVolumes();
}

void composeMedium(Medium medium)
{
    Lock lock;
    require(lock.fd >= 0 && !flock(lock.fd, LOCK_EX | LOCK_NB), "deployment busy");
    require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr),
            "private media mounts");
    filesystem(esp, 0x4d44);
    filesystem(recovery, 0xef53);
    mountedVolumes(true);
    require(fs::is_empty(esp), "expected empty media ESP");
    for (const auto &item : fs::directory_iterator(recovery))
        require(item.path().filename() == "lost+found" && !item.is_symlink()
                && item.is_directory() && fs::is_empty(item.path()), "expected empty recovery volume");

    const auto release = verify(source, 0, {});
    const bool offline = medium == Medium::Offline;
    release.rescue.check(source / "recovery.efi");
    release.runtime.check(source / "recovery.runtime");
    release.manager.check(source / "manager.efi");
    if (offline) {
        release.system.check(source / "installed.efi");
        release.payload.check(source / "system.full");
    }
    capacity(esp, release.rescue.size + release.manager.size + (16ULL << 20));
    capacity(recovery, release.recoveryBytes + (1ULL << 30) + (offline ? release.offlineBytes() : 0));
    initialize(recovery);
    deploy(recovery, source / "recovery.runtime", release, false);
    if (offline)
        retainOffline(release);

    const auto rescue = "tilanux-recovery-" + std::to_string(release.sequence);
    fs::create_directories(entries);
    fs::create_directories(images);
    fs::create_directories(esp / "EFI/BOOT");
    publish(esp / "loader/loader.conf", "editor no\ndefault " + rescue + ".conf\ntimeout 0\n", false);
    install(source / "recovery.efi", images / (rescue + ".efi"), release.rescue);
    entry(rescue, 0);
    mountedVolumes(true);
    install(source / "manager.efi", esp / "EFI/BOOT/BOOTX64.EFI", release.manager);
}

void execute(Operation op)
{
    Lock lock;
    require(lock.fd >= 0 && flock(lock.fd, LOCK_EX | LOCK_NB) == 0, "deployment busy");
    if (op == Operation::Offline) {
        inspectOffline();
        return;
    }
    // logind creates a per-user tmpfs during PAM startup. A private
    // namespace created earlier never sees that mount or the frame report.
    if (op == Operation::Health) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::minutes(4);
        while (!graphical()) {
            require(std::chrono::steady_clock::now() < deadline, "greeter deadline");
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }
    require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr), "private mounts");
    const bool fresh = op == Operation::Initialize;
    if (!fresh) {
        const auto disk = discover(variable("LoaderDevicePartUUID"));
        require(fs::equivalent(disk.pool, "/dev/block/" + line("/run/tilanux/pool")), "pool changed");
        fs::create_directory(esp);
        require(!mount(disk.esp.c_str(), esp.c_str(), "vfat", MS_NOSUID | MS_NODEV | MS_NOEXEC,
                       "umask=0077"), "ESP mount");
        require(!mount(nullptr, "/sysroot", nullptr, MS_BIND | MS_REMOUNT, nullptr), "sysroot remount");
    }
    filesystem(esp, 0x4d44);
    filesystem(pool, 0xef53);
    if (fresh || op == Operation::Stage)
        stage(fresh);
    else if (op == Operation::Health) {
        try {
            health();
        } catch (const std::exception &error) {
            if (fs::exists("/run/tilanux/counted")) {
                // Shutdown can stop journald before the failed unit is reported.
                // Keep one durable record per consumed systemd-boot attempt.
                const auto id = line("/run/tilanux/counted");
                const auto slot = fs::exists(entries / (id + "+0-2.conf")) ? ".failure-2" : ".failure-1";
                publish(state / (id + slot), line("/proc/sys/kernel/random/boot_id") + " " + error.what());
                run({"/usr/bin/systemctl", "--no-block", "reboot"});
            }
            throw;
        }
    } else if (op == Operation::Inspect) {
        run({"/usr/bin/ostree", "admin", "status"});
        std::cout << "Booted " << line("/run/tilanux/commit")
                  << " SecureBoot=" << line("/run/tilanux/secure") << '\n';
        for (const auto &key : {"accepted", "previous", "trial", "recovery", "failure", "highest"}) {
            if (fs::exists(state / key))
                std::cout << key << ' ' << line(state / key) << '\n';
        }
    } else if (op == Operation::Prune) {
        require(!fs::exists(state / "trial") && line(state / name(sequence(state / "accepted"))) == line("/run/tilanux/commit"),
                "cannot prune during trial or fallback");
        run({"/usr/bin/ostree", "--repo=/sysroot/ostree/repo", "prune", "--refs-only"});
    } else if (op == Operation::RestoreDefault) {
        require(!fs::exists(state / "trial"), "trial pending");
        run({"/usr/bin/bootctl", "set-default", ""});
    } else {
        require(!fs::exists(state / "trial"), "trial pending");
        const auto target = op == Operation::Recovery ? line(state / "recovery") : name(sequence(state / "previous"));
        require(target.starts_with("tilanux-") && target.find('/') == std::string::npos
                && fs::exists(entries / (target + ".conf")), "unavailable selection");
        verifyImage(target);
        const bool persistent = op == Operation::Rollback;
        run({"/usr/bin/bootctl", persistent ? "set-default" : "set-oneshot", target + ".conf"});
        require(variable(persistent ? "LoaderEntryDefault" : "LoaderEntryOneShot") == target + ".conf",
                "firmware selection readback");
    }
    if (!fresh)
        require(!umount(esp.c_str()), "ESP unmount");
}
} // namespace tilanux::deployment
