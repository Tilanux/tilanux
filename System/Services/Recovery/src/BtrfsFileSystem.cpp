// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "BtrfsFileSystem.h"

#include "FileDescriptor.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <linux/btrfs.h>
#include <linux/magic.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/vfs.h>

namespace tilanux::recovery {
namespace {

static_assert(BTRFS_FSID_SIZE == sizeof(BtrfsUuid));
static_assert(BTRFS_UUID_SIZE == sizeof(BtrfsUuid));

// The inode number of every subvolume's root directory
// (BTRFS_FIRST_FREE_OBJECTID in the kernel's on-disk format).
constexpr ino_t kSubvolumeRootInode = 256;

BtrfsUuid toUuid(const unsigned char* bytes)
{
    BtrfsUuid uuid;
    std::memcpy(uuid.data(), bytes, uuid.size());
    return uuid;
}

} // namespace

std::string formatBtrfsUuid(const BtrfsUuid& bytes)
{
    char text[37];
    std::snprintf(text, sizeof(text),
                  "%02x%02x%02x%02x-%02x%02x-%02x%02x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                  bytes[0], bytes[1], bytes[2], bytes[3], bytes[4], bytes[5], bytes[6], bytes[7],
                  bytes[8], bytes[9], bytes[10], bytes[11], bytes[12], bytes[13], bytes[14], bytes[15]);
    return text;
}

Outcome<std::string> fileSystemUuid(const std::string& path)
{
    const FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!fd.isValid())
        return Failure{"cannot open " + path + ": " + std::strerror(errno)};
    btrfs_ioctl_fs_info_args info{};
    if (::ioctl(fd.get(), BTRFS_IOC_FS_INFO, &info) != 0)
        return Failure{"cannot read the Btrfs file system UUID of " + path + ": " + std::strerror(errno)};
    return formatBtrfsUuid(toUuid(info.fsid));
}

Outcome<std::optional<SubvolumeIdentity>> subvolumeAt(const std::string& path)
{
    // O_NOFOLLOW: a subvolume is a directory, never what a link points to.
    const FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (!fd.isValid()) {
        if (errno == ENOENT)
            return std::optional<SubvolumeIdentity>{};
        return Failure{"cannot open " + path + ": " + std::strerror(errno)};
    }
    struct statfs fileSystem{};
    if (::fstatfs(fd.get(), &fileSystem) != 0)
        return Failure{"cannot read the file system of " + path + ": " + std::strerror(errno)};
    if (fileSystem.f_type != BTRFS_SUPER_MAGIC)
        return Failure{path + " is not on a Btrfs file system"};
    struct stat status{};
    if (::fstat(fd.get(), &status) != 0)
        return Failure{"cannot read " + path + ": " + std::strerror(errno)};
    if (status.st_ino != kSubvolumeRootInode)
        return Failure{path + " is a directory, not a Btrfs subvolume"};

    btrfs_ioctl_get_subvol_info_args info{};
    if (::ioctl(fd.get(), BTRFS_IOC_GET_SUBVOL_INFO, &info) != 0)
        return Failure{"cannot read the Btrfs subvolume " + path + ": " + std::strerror(errno)};
    SubvolumeIdentity identity;
    identity.id = info.treeid;
    identity.uuid = toUuid(info.uuid);
    identity.parentUuid = toUuid(info.parent_uuid);
    return std::optional<SubvolumeIdentity>(identity);
}

Outcome<BtrfsTopLevel> BtrfsTopLevel::mount(const std::string& device, std::string_view expectedUuid)
{
    auto directory = ScopedDirectory::create("/run", "tilanux-recovery-top-level.");
    if (!directory)
        return Failure{directory.error()};
    auto mounted = ScopedMount::mount(device, directory.value().path(), "btrfs",
                                      MS_RDONLY | MS_NOSUID | MS_NODEV | MS_NOEXEC, "subvolid=5");
    if (!mounted)
        return Failure{"cannot mount the top level of the root file system: " + mounted.error()};
    const auto uuid = fileSystemUuid(directory.value().path());
    if (!uuid)
        return Failure{uuid.error()};
    if (uuid.value() != expectedUuid)
        return Failure{device + " holds the Btrfs file system " + uuid.value() + ", not the root file system "
                       + std::string(expectedUuid)};
    return BtrfsTopLevel(std::move(directory).value(), std::move(mounted).value());
}

} // namespace tilanux::recovery
