// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <libfdisk/libfdisk.h>
#include <memory>
#include <sys/file.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace tilanux::storage;

namespace {
Footprint measurements()
{
    std::ifstream stream("measurements");
    Footprint f{};
    require(bool(stream >> f.normalPairs >> f.recoveryPairs >> f.loaderAndTrust >> f.bootStaging
                        >> f.expandedSystem >> f.systemWorkspace >> f.onlinePayload
                        >> f.recoveryImages >> f.recoveryStaging), "Missing fixture sizes");
    return f;
}

void prepare()
{
    const Handle file("target.raw", O_RDWR);
    struct stat info {};
    require(!fstat(file.fd, &info) && S_ISREG(info.st_mode) && info.st_nlink == 1
            && !flock(file.fd, LOCK_EX | LOCK_NB), "Disposable regular file required");
    uint32_t sector = 0;
    uint64_t start = 0;
    require(bool(std::cin >> sector >> start) && (sector == 512 || sector == 4096), "Fixture geometry");
    const Geometry disk{static_cast<uint64_t>(info.st_size), sector, 4096};
    std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)> c(fdisk_new_context(), fdisk_unref_context);
    require(c && !fdisk_disable_dialogs(c.get(), 1) && !fdisk_save_user_sector_size(c.get(), 4096, sector)
            && !fdisk_assign_device_by_fd(c.get(), file.fd, "target.raw", 0), "Open fixture");
    const auto parts = stageTable(c.get(), disk, {start, disk.bytes - start - MiB}, measurements(),
                                  {32 * MiB, GiB, 256 * MiB, 256 * MiB});
    require(!fdisk_write_disklabel(c.get()) && !fsync(file.fd), "Write GPT fixture");
    for (const auto &part : parts)
        std::cout << part.range.start << ' ' << part.range.bytes << ' ' << part.guid << '\n';
}

void reject(const char *name, auto operation)
{
    try {
        operation();
    } catch (const std::runtime_error &e) {
        std::cout << "Rejected " << name << ": " << e.what() << std::endl;
        return;
    }
    throw std::logic_error(std::string("Accepted unsafe ") + name);
}

void inspect()
{
    require(fs::is_directory("/sys/firmware/efi") && line("/sys/block/vda/serial") == "TilanuxFixture",
            "Disposable UEFI guest required");
    std::ifstream record("association");
    Association expected;
    record >> expected.disk;
    for (auto &id : expected.volumes)
        record >> id.partition >> id.filesystem;
    require(bool(record), "Missing association");
    const auto disks = inventory();
    const auto sizes = measurements();
    const auto layout = resolve(disks, expected, sizes);
    const auto &disk = layout.disk();
    require(disks.size() == 2 && disk.serial == "TilanuxFixture", "Unexpected test topology");
    const auto &spare = disks.front() == disk ? disks.back() : disks.front();
    require(spare.serial == "TilanuxSpare" && spare.parts.size() == 1, "Unexpected spare");
    reject("mounted target", [&] { FreshTarget busy(disk, spare); });
    reject("source target", [&] { FreshTarget source(spare, spare); });
    auto stale = spare;
    ++stale.generation;
    reject("stale device", [&] { FreshTarget old(stale, disk); });
    {
        FreshTarget target(spare, disk);
        reject("concurrent target", [&] { FreshTarget other(spare, disk); });
        const auto planned = target.plan({97 * MiB, spare.geometry.bytes - 98 * MiB}, sizes,
                                         {32 * MiB, GiB, 256 * MiB, 256 * MiB});
        require(planned.front().number == 2 && planned.back().number == 5, "Wrong spare plan");
    }
    const auto &esp = layout[Role::Esp];
    const auto &system = layout[Role::System];
    const auto &data = layout[Role::Data];
    const auto &recovery = layout[Role::Recovery];
    MountedRole root(layout, Role::System, "/");
    MountedRole home(layout, Role::Data, "/home");
    MountedRole boot(layout, Role::Esp, "/boot/efi");
    root.verify(std::max(8 * GiB, sizes.expandedSystem) + 2 * GiB);
    home.verify(sizes.onlinePayload + 2 * GiB);
    boot.verify(256 * MiB + sizes.bootStaging + sizes.recoveryPairs);
    reject("insufficient ESP", [&] { boot.verify(esp.range.bytes); });
    reject("insufficient Data", [&] { home.verify(data.range.bytes); });
    reject("unmounted Recovery", [&] { MountedRole(layout, Role::Recovery, "/var/lib/tilanux-recovery"); });
    reject("wrong mount", [&] { MountedRole(layout, Role::Data, "/"); });
    reject("duplicate disk", [&] { resolve({disk, disk}, expected, sizes); });
    auto changed = expected;
    changed.volumes[2].filesystem = system.uuid;
    reject("wrong filesystem", [&] { resolve(disks, changed, sizes); });
    if (disk.parts.size() > roles.size()) {
        const auto &foreign = disk.parts.front();
        changed = expected;
        changed.volumes[0] = {foreign.guid, foreign.uuid};
        reject("foreign ESP", [&] { resolve(disks, changed, sizes); });
    }
    require(!mount(node(disk, recovery.number).c_str(), "/var/lib/tilanux-recovery", "ext4",
                   MS_NODEV | MS_NOSUID | MS_NOEXEC, nullptr), "Mount Recovery");
    {
        MountedRole mounted(layout, Role::Recovery, "/var/lib/tilanux-recovery");
        mounted.verify(sizes.recoveryImages + sizes.recoveryStaging + GiB);
    }
    require(!umount("/var/lib/tilanux-recovery"), "Release Recovery");
    require(!mount("/home", "/boot/efi", nullptr, MS_BIND, nullptr), "Inject mount substitution");
    reject("overmounted ESP", [&] { boot.verify(1); });
    require(!umount("/boot/efi"), "Remove test bind");
    const int fd = boot.directory(1);
    struct stat info {};
    require(!fstatat(fd, "fixture", &info, AT_SYMLINK_NOFOLLOW) && S_ISDIR(info.st_mode),
            "Pinned ESP directory mismatch");
    std::cout << "Verified four roles on " << disk.geometry.logical << "/" << disk.geometry.physical << std::endl;
}
} // namespace

int main(int argc, char **argv)
{
    try {
        require(argc == 2, "Missing test mode");
        const std::string mode = argv[1];
        if (mode == "prepare")
            prepare();
        else if (mode == "inspect")
            inspect();
        else
            throw std::invalid_argument("Unknown test mode");
    } catch (const std::exception &error) {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}
