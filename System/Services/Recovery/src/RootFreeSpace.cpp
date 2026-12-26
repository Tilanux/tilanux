// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "RootFreeSpace.h"

#include "FileDescriptor.h"
#include "RecoveryConfiguration.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <limits>
#include <linux/magic.h>
#include <sys/vfs.h>

namespace tilanux::recovery {
namespace {

constexpr std::uint64_t kMiB = 1024ULL * 1024;
constexpr std::uint64_t kGiB = 1024ULL * kMiB;

} // namespace

Outcome<std::uint64_t> rootFileSystemAvailableBytes()
{
    const FileDescriptor root(::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!root.isValid())
        return Failure{std::string("cannot open the root directory: ") + std::strerror(errno)};
    struct statfs info{};
    if (::fstatfs(root.get(), &info) != 0)
        return Failure{std::string("cannot read the root file system's free space: ") + std::strerror(errno)};
    if (static_cast<unsigned long>(info.f_type) != BTRFS_SUPER_MAGIC)
        return Failure{"the root file system is not Btrfs"};
    if (info.f_frsize <= 0)
        return Failure{"the root file system reports a fragment size of " + std::to_string(info.f_frsize)};

    const auto blocks = static_cast<std::uint64_t>(info.f_bavail);
    const auto blockSize = static_cast<std::uint64_t>(info.f_frsize);
    if (blocks > std::numeric_limits<std::uint64_t>::max() / blockSize)
        return Failure{"the root file system reports more free space than 2^64 bytes"};
    return blocks * blockSize;
}

FreeSpaceAssessment assessFreeSpace(std::uint64_t availableBytes, std::uint64_t minimumBytes)
{
    const std::string measured = "The root file system has " + describeBytes(availableBytes) + " free";
    if (availableBytes >= minimumBytes)
        return {FreeSpace::Sufficient, measured + ", at least the " + describeBytes(minimumBytes)
                                           + " recovery protection keeps free for a snapshot."};
    return {FreeSpace::BelowThreshold,
            measured + ", less than the " + describeBytes(minimumBytes)
                + " recovery protection keeps free for a snapshot (min_free_bytes in "
                + kRecoveryConfigurationPath
                + "). Free space on the root file system, then try again."};
}

std::string describeBytes(std::uint64_t bytes)
{
    const std::uint64_t unit = bytes >= kGiB ? kGiB : kMiB;
    // The remainder is below the unit, at most 2^30, so ten times it fits.
    const std::uint64_t whole = bytes / unit;
    const std::uint64_t tenths = (bytes % unit) * 10 / unit;
    return std::to_string(whole) + "." + std::to_string(tenths) + (unit == kGiB ? " GiB" : " MiB") + " ("
        + std::to_string(bytes) + " bytes)";
}

} // namespace tilanux::recovery
