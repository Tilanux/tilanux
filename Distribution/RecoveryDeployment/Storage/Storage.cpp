// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <linux/magic.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace tilanux::storage {
namespace {
int openPath(const Path &path, int flags, mode_t mode)
{
    open_how how{};
    how.mode = mode;
    how.flags = static_cast<unsigned>(flags | O_CLOEXEC | O_NONBLOCK);
    how.resolve = RESOLVE_NO_SYMLINKS;
    const auto fd = syscall(SYS_openat2, AT_FDCWD, path.c_str(), &how, sizeof(how));
    if (fd < 0)
        throw std::system_error(errno, std::generic_category(), path.string());
    return static_cast<int>(fd);
}

uint64_t mountId(int fd)
{
    struct statx info {};
    require(!statx(fd, "", AT_EMPTY_PATH, STATX_MNT_ID, &info)
            && (info.stx_mask & STATX_MNT_ID), "Missing mount identity");
    return info.stx_mnt_id;
}
} // namespace

Handle::Handle(const Path &path, int flags, mode_t mode) : fd(openPath(path, flags, mode)) {}
Handle::~Handle() { close(fd); }

std::string line(const Path &path)
{
    // sysfs block entries are links. Resolve these kernel-owned paths only.
    const Handle file(fs::canonical(path), O_RDONLY);
    std::array<char, 4096> buffer{};
    ssize_t count;
    do {
        count = ::read(file.fd, buffer.data(), buffer.size());
    } while (count < 0 && errno == EINTR);
    require(count > 0 && static_cast<size_t>(count) < buffer.size(), "Invalid attribute " + path.string());
    std::string result(buffer.data(), static_cast<size_t>(count));
    if (result.back() == '\n')
        result.pop_back();
    require(!result.empty() && result.find_first_of("\r\n\0", 0, 3) == std::string::npos,
            "Invalid line " + path.string());
    return result;
}

MountedRole::MountedRole(const ResolvedLayout &layout, Role role, const Path &mountpoint)
    : disk(layout.disk()), part(layout[role]), path(mountpoint), device(disk.node, O_RDONLY),
      volume(node(disk, part.number), O_RDONLY), root(path, O_RDONLY | O_DIRECTORY)
{
    require(path.is_absolute() && path.lexically_normal() == path, "Unsafe mount path");
    verify(0);
}

int MountedRole::directory(uint64_t requiredFree) const
{
    verify(requiredFree);
    return root.fd;
}

void MountedRole::verify(uint64_t requiredFree) const
{
    const auto disks = inventory();
    require(std::find(disks.begin(), disks.end(), disk) != disks.end(), "Disk topology changed");
    sameDisk(disk, device);
    samePartition(disk, part, volume);
    Partition actual{};
    identify(actual, volume);
    require(actual.format == part.format && actual.uuid == part.uuid && actual.version == part.version, "Filesystem replaced");
    const Handle current(path, O_RDONLY | O_DIRECTORY);
    struct stat dir {}, block {};
    struct statfs type {};
    struct statvfs space {};
    require(!fstat(root.fd, &dir) && !fstat(volume.fd, &block) && dir.st_dev == block.st_rdev
            && mountId(current.fd) == mountId(root.fd)
            && !fstatfs(root.fd, &type) && type.f_type == (part.format == "vfat" ? MSDOS_SUPER_MAGIC : EXT4_SUPER_MAGIC)
            && dir.st_ino == (part.format == "vfat" ? 1U : 2U), "Missing or substituted volume root");
    require(!fstatvfs(root.fd, &space) && !(space.f_flag & ST_RDONLY) && space.f_frsize
            && space.f_bavail <= UINT64_MAX / space.f_frsize
            && space.f_bavail * space.f_frsize >= requiredFree, "Read-only or insufficient volume space");
}
} // namespace tilanux::storage
