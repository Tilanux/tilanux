// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Boot.h"
#include "Deploy.h"

#include <fcntl.h>
#include <iostream>
#include <optional>
#include <sched.h>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
const Path esp = "/boot/efi";
const Path rescue = "/var/lib/tilanux-recovery";
const Path state = "/var/lib/tilanux";
const auto owner = Path("/") / registration;

ResolvedLayout installed(const std::string &record)
{
    const auto data = parse(record);
    require(data.at("schema") == 1 && data.at("architecture") == "amd64" && data.at("roles").size() == 4
            && parse(readFile(state / "setup.json", 8192)).at("installation") == data.at("installation"),
            "Wrong installed system");
    Association association{data.at("disk"), {}};
    for (size_t i = 0; i < roles.size(); ++i) {
        const auto &part = data.at("roles").at(i);
        association.volumes[i] = {part.at("partition"), part.at("filesystem")};
    }
    const auto layout = resolveInstalled(inventory(), association);
    for (size_t i = 0; i < roles.size(); ++i) {
        const auto &part = data.at("roles").at(i);
        const auto &range = layout[roles[i]].range;
        require(range.start == part.at("start") && range.bytes == part.at("bytes"), "Partition geometry changed");
    }
    MountedRole(layout, Role::System, "/").verify(0);
    MountedRole(layout, Role::Esp, esp).verify(0);
    require(readFile(esp / "EFI/Tilanux/installation-association.json", 8192) == record
            && !fs::exists(esp / "EFI/Microsoft"), "Wrong Tilanux EFI volume");
    return layout;
}

void selectRecovery(const ResolvedLayout &layout, const std::string &record)
{
    verifyTrust();
    const auto &part = layout[Role::Recovery];
    const Handle device(node(layout.disk(), part.number), O_RDONLY);
    samePartition(layout.disk(), part, device);
    // This private namespace is destroyed on every exit, including errors.
    const Handle dir(rescue, O_RDONLY | O_DIRECTORY);
    const auto path = "/proc/self/fd/" + std::to_string(device.fd);
    require(fs::is_empty(rescue) && !mount(path.c_str(), rescue.c_str(), "ext4",
            MS_RDONLY | MS_NODEV | MS_NOSUID | MS_NOEXEC, "noload"), "Recovery is busy or unavailable");
    struct stat volume{}, mounted{};
    require(!fstat(device.fd, &volume) && !stat(rescue.c_str(), &mounted) && mounted.st_dev == volume.st_rdev
            && mounted.st_ino == 2 && readFile(rescue / "metadata/installation-association.json", 8192) == record,
            "Recovery association changed");
    const Image image(parse(readFile(Path("/") / selectionPath, 8192)));
    require(parse(readFile(rescue / "metadata/prepared.json", 8192)) == image.metadata, "Wrong active Recovery");
    image.checkBoot(rescue, esp, part);
    const auto entry = image.entry(esp).filename().string();
    require(!umount(rescue.c_str()), "Cannot release Recovery volume");
    const auto once = variables / "LoaderEntryOneShot-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f";
    require(!fs::exists(once) && !fs::exists(variables / ("BootNext" + globalVendor)),
            "A one-shot restart is already pending");
    auto selected = readFile(variables / "LoaderDevicePartUUID-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f", 128);
    // systemd-boot exports uppercase GUIDs. Inventory canonicalizes GPT
    // identifiers to lowercase. Keep the full UTF-16LE shape and terminator.
    for (size_t i = 4; i < selected.size(); i += 2)
        if (selected[i] >= 'A' && selected[i] <= 'F')
            selected[i] = static_cast<char>(selected[i] - 'A' + 'a');
    auto encoded = [](const std::string &value) {
        std::string result;
        for (char c : value) {
            result += c;
            result += '\0';
        }
        return result + std::string(2, '\0');
    };
    require(selected.substr(4) == encoded(layout[Role::Esp].guid), "Booted from another ESP");
    MountedRole(layout, Role::Esp, esp).verify(0);
    run({"/usr/bin/bootctl", "--esp-path=/boot/efi", "set-oneshot", entry});
    require(readFile(once, 1024).substr(4) == encoded(entry), "One-shot EFI selection failed");
}

void maintain(int argc, char **argv)
{
    require(!getuid() && !geteuid() && argc >= 2, "Administrator authorization required");
    const std::string action = argv[1];
    require(!getenv("PKEXEC_UID") || (action == "recovery" && argc == 2), "Invalid interactive request");
    std::optional<Image> image;
    if (argc == 4 && action == "package") {
        require(strlen(argv[3]) < 8192, "Invalid Recovery manifest");
        image.emplace(parse(std::string(argv[3]) + "\n"));
        const auto package = getenv("DPKG_MAINTSCRIPT_PACKAGE");
        const auto script = getenv("DPKG_MAINTSCRIPT_NAME");
        const std::string step = argv[2];
        require(package && script && (step == "activate" ? std::string(package) == "tilanux-recovery"
                : package == image->package) && std::string(script) == (step == "unpack" ? "preinst"
                : step == "remove" ? "prerm" : step == "removed" ? "postrm" : "postinst"),
                "Invalid Recovery maintainer script");
        // Initial installation owns the mount namespace and the verified
        // release outside dpkg's target chroot. No /proc or host devices there.
        const Path lease = "/run/tilanux-deploy";
        if (fs::exists(lease)) {
            struct stat file{}, system{}, recovery{}, boot{};
            require(!fs::exists("/proc/self") && !stat(lease.c_str(), &file) && !file.st_uid
                    && (file.st_mode & 07777) == 0600 && !stat("/", &system)
                    && !stat(rescue.c_str(), &recovery) && !stat(esp.c_str(), &boot)
                    && system.st_dev != recovery.st_dev && system.st_dev != boot.st_dev
                    && recovery.st_dev != boot.st_dev && recovery.st_ino == 2 && boot.st_ino == 1
                    && (step == "unpack" || step == "prepare" || step == "activate")
                    && readFile(lease, 8192) == std::to_string(recovery.st_dev) + "\n"
                        + std::to_string(boot.st_dev) + "\n" + image->metadata.dump() + "\n",
                    "Invalid installation lease");
            return;
        }
    } else {
        require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr),
                "Cannot isolate boot mounts");
    }
    const Handle lock("/run/tilanux-boot.lock", O_RDWR | O_CREAT, 0600);
    require(!flock(lock.fd, LOCK_EX | LOCK_NB), "Boot maintenance already running");
    const auto record = readFile(owner, 8192);
    const auto layout = installed(record);
    if (image)
        packageAction(argv[2], *image, layout, record);
    else if (action == "recovery" && argc == 2)
        selectRecovery(layout, record);
    else if (action == "loader" && argc == 2)
        installLoader("/", layout);
    else if (action == "add" && argc == 3)
        installKernel("/", layout, argv[2]);
    else if (action == "remove" && argc == 3)
        removeKernel("/", layout, argv[2]);
    else
        throw std::invalid_argument("Unknown boot operation");
}
} // namespace
} // namespace tilanux::installation

int main(int argc, char **argv)
{
    try {
        tilanux::installation::maintain(argc, argv);
    } catch (const std::exception &error) {
        std::cerr << "Tilanux boot: " << error.what() << '\n';
        return 1;
    }
}
