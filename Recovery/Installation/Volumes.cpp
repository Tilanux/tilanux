// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Transaction.h"

#include <fcntl.h>
#include <linux/fs.h>
#include <linux/loop.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
constexpr unsigned long restricted = MS_NODEV | MS_NOSUID | MS_NOEXEC;

std::string pinned(const Handle &device)
{
    return "/proc/self/fd/" + std::to_string(device.fd);
}

void verifyVolume(const Disk &disk, const Partition &part, const Handle &file)
{
    samePartition(disk, part, file);
    Partition actual{};
    identify(actual, file);
    require(actual.format == part.format && actual.uuid == part.uuid && actual.version == part.version,
            "Filesystem changed or mounted incorrectly");
}
} // namespace

Source runningSource()
{
    Source source{};
    std::istringstream in(readFile("/run/tilanux/source", 4096));
    std::string kind, device, extra;
    in >> kind >> source.filesystem;
    source.external = kind == "external";
    if (!source.external)
        in >> source.partition;
    require((source.external || kind == "internal") && (in >> source.token >> device >> source.loop)
            && !(in >> extra) && source.token == line("/usr/lib/tilanux/recovery-version")
            && device.starts_with("/dev/") && source.loop.starts_with("/dev/loop"), "Invalid boot source");
    source.device = device;
    const Handle volume(device, O_RDONLY), loop(source.loop, O_RDONLY);
    const Handle image(medium / "images" / source.token / "recovery.squashfs", O_RDONLY);
    struct stat block{}, backing{}, root{}, loopDevice{};
    struct statvfs state{};
    loop_info64 info{};
    Partition actual{};
    identify(actual, volume);
    require(!fstat(volume.fd, &block) && !fstat(image.fd, &backing) && !fstat(loop.fd, &loopDevice)
            && !stat("/", &root) && root.st_dev == loopDevice.st_rdev
            && S_ISBLK(block.st_mode) && block.st_rdev == backing.st_dev
            && !ioctl(volume.fd, BLKGETDISKSEQ, &source.generation)
            && !ioctl(loop.fd, LOOP_GET_STATUS64, &info) && (info.lo_flags & LO_FLAGS_READ_ONLY)
            && info.lo_inode == backing.st_ino && info.lo_device == backing.st_dev
            && !fstatvfs(image.fd, &state) && (state.f_flag & ST_RDONLY)
            && actual.format == (source.external ? "iso9660" : "ext4") && actual.uuid == source.filesystem,
            "Recovery source changed or is writable");
    return source;
}

void checkVolume(const Disk &disk, const Partition &part, const Path &path, uint64_t required)
{
    const Handle volume(node(disk, part.number), O_RDONLY);
    verifyVolume(disk, part, volume);
    const Handle directory(path, O_RDONLY | O_DIRECTORY);
    struct stat mounted{}, block{};
    struct statvfs space{};
    require(!fstat(directory.fd, &mounted) && !fstat(volume.fd, &block) && mounted.st_dev == block.st_rdev
            && mounted.st_ino == (part.type == espType ? 1U : 2U)
            && !mounted.st_uid && !(mounted.st_mode & 0022), "Unsafe volume root or mount identity");
    require(!fstatvfs(directory.fd, &space) && space.f_frsize && space.f_bavail <= UINT64_MAX / space.f_frsize
            && space.f_bavail * space.f_frsize >= required, "Insufficient free space on " + path.filename().string());
}

void Mounts::attach(const Disk &disk, const Partition &part, const Path &path, bool ro, bool executable)
{
    require((part.type == espType && part.format == "vfat" && part.version == "FAT32")
            || (part.type == linuxType && part.format == "ext4"), "Unsupported volume format");
    const Handle volume(node(disk, part.number), O_RDONLY);
    verifyVolume(disk, part, volume);
    privateDirectory(path);
    const auto options = part.type == espType ? "umask=0077" : ro ? "noload" : nullptr;
    // FAT has no journal. Commit its metadata synchronously even when
    // writing via the management bind mount inside the target.
    const auto durability = !ro && part.type == espType ? MS_SYNCHRONOUS | MS_DIRSYNC : 0;
    const auto flags = (executable ? MS_NODEV | MS_NOSUID : restricted) | (ro ? MS_RDONLY : 0) | durability;
    require(!mount(pinned(volume).c_str(), path.c_str(), part.format.c_str(), flags, options),
            "Cannot mount " + path.filename().string());
    paths.push_back(path);
    checkVolume(disk, part, path);
}

void Mounts::bind(const Path &path, const Path &to)
{
    const Handle from(path, O_RDONLY), target(to, O_RDONLY);
    require(!mount(pinned(from).c_str(), pinned(target).c_str(), nullptr, MS_BIND, nullptr), "Cannot bind target mount");
    paths.push_back(to);
}

void Mounts::manageSource()
{
    require(!managing && !runningSource().external
            && !mount(nullptr, medium.c_str(), nullptr, MS_REMOUNT | restricted, nullptr),
            "Cannot open controlled Recovery management mount");
    managing = true;
}

void Mounts::release(const Path &path)
{
    require(!paths.empty() && paths.back() == path, "Incorrect unmount order");
    if (fs::is_directory(path))
        flush(path);
    require(!umount(path.c_str()), "Cannot release " + path.filename().string());
    paths.pop_back();
}

void Mounts::close()
{
    while (!paths.empty())
        release(paths.back());
    if (managing) {
        require(!mount(nullptr, medium.c_str(), nullptr, MS_REMOUNT | MS_RDONLY | restricted, nullptr),
                "Cannot restore read-only Recovery mount");
        managing = false;
    }
}

Mounts::~Mounts()
{
    try { close(); }
    catch (const std::exception &error) { fprintf(stderr, "Mount cleanup failed: %s\n", error.what()); }
}

void format(const Disk &disk, const Partition &part, const std::string &id)
{
    {
        const Handle available(node(disk, part.number), O_RDONLY | O_EXCL);
        verifyVolume(disk, part, available);
    }
    const Handle file(node(disk, part.number), O_RDWR);
    verifyVolume(disk, part, file);
    const auto path = "/proc/" + std::to_string(getpid()) + "/fd/" + std::to_string(file.fd);
    if (part.type == espType) {
        require(part.format.empty() && id.size() == 9, "ESP already in use");
        run({"/usr/sbin/mkfs.fat", "-F", "32", "-s", disk.geometry.logical == 4096 ? "1" : "8",
             "-i", id.substr(0, 4) + id.substr(5), path});
    } else {
        require(part.type == linuxType && (part.format.empty() || part.format == "ext4"), "Unsafe target format");
        run({"/usr/sbin/mkfs.ext4", "-F", "-q", "-m", "0", "-U", id, path});
    }
    require(!fsync(file.fd), "Format sync failed");
    samePartition(disk, part, file);
    run({"/usr/bin/udevadm", "settle", "--timeout=45"});
    Partition actual{};
    identify(actual, file);
    require(actual.uuid == id, "Format did not establish intended identity");
}
} // namespace tilanux::installation
