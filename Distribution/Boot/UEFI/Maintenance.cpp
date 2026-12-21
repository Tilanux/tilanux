// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Boot.h"

#include <fcntl.h>
#include <iostream>
#include <regex>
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
    const auto manifest = parse(readFile(state / "recovery.json", 8192));
    const std::string id = manifest.at("release");
    require(id.size() <= 128 && std::regex_match(id, std::regex("tilanux-[a-z0-9.-]+-amd64")),
            "Unexpected Recovery release");
    const auto image = rescue / "images" / id;
    require(parse(readFile(image / "image-manifest.json", 8192)) == manifest, "Recovery metadata changed");
    const auto files = esp / "EFI/Tilanux" / id;
    const auto check = [&](const char *name, const Path &file) {
        const auto &metadata = manifest.at(name);
        Artifact artifact{metadata.at("size"), metadata.at("sha256")};
        require(artifact.size && artifact.size < 8 * GiB, "Invalid Recovery file size");
        artifact.check(file);
    };
    check("runtime", image / "recovery.squashfs");
    check("kernel", files / "recovery-linux");
    check("initramfs", files / "recovery-initrd");
    const auto entry = "tilanux-recovery-" + id + ".conf";
    require(readFile(esp / "loader/entries" / entry, 8192) == recoveryEntry(id, part), "Invalid Recovery boot entry");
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
    require(!unshare(CLONE_NEWNS) && !mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr),
            "Cannot isolate boot mounts");
    const Handle lock("/run/tilanux-boot.lock", O_RDWR | O_CREAT, 0600);
    require(!flock(lock.fd, LOCK_EX | LOCK_NB), "Boot maintenance already running");
    const auto record = readFile(owner, 8192);
    const auto layout = installed(record);
    if (action == "recovery" && argc == 2)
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
