// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <cstdint>
#include <string>

namespace tilanux::recovery {

// The bytes the root Btrfs file system can still store: statfs(2) on /,
// f_bavail blocks of f_frsize bytes. A failure unless / is Btrfs.
//
// On Btrfs, f_bavail is the kernel's own estimate (btrfs_statfs in
// fs/btrfs/super.c; the same in Linux 6.12, Debian trixie's): the free
// space of the allocated data block groups, less that of read-only ones,
// plus what the unallocated space of every device can still take as data
// chunks of the file system's profile (btrfs_calc_avail_data_space),
// divided by the profile's number of copies; and 0 once metadata is
// exhausted (no metadata chunk can be allocated and the global reserve
// does not fit in what is left). It is therefore not the raw device
// space a plain sum of BTRFS_IOC_SPACE_INFO figures gives: it accounts for
// RAID profiles and per-device allocation, which `btrfs filesystem usage`
// approximates over all devices at once, and it reports a file system
// whose metadata is full as full although its data block groups have room.
// It remains an estimate of new data: compression, and the metadata a
// snapshot and a package change need, make what a transaction consumes
// differ from the bytes it writes. That is what the threshold's margin is
// for.
Outcome<std::uint64_t> rootFileSystemAvailableBytes();

enum class FreeSpace {
    Sufficient,
    BelowThreshold,
};

struct FreeSpaceAssessment
{
    FreeSpace verdict = FreeSpace::BelowThreshold;
    // Complete sentences naming the measured space and the threshold.
    std::string reason;
};

// Sufficient when `availableBytes` is at least `minimumBytes`
// (min_free_bytes of the recovery configuration); one byte less is below
// the threshold, and a threshold of 0 is always met.
FreeSpaceAssessment assessFreeSpace(std::uint64_t availableBytes, std::uint64_t minimumBytes);

// "3.9 GiB (4294967295 bytes)": GiB from 1 GiB, MiB below, one decimal
// rounded down so a value below a threshold never reads as equal to it.
std::string describeBytes(std::uint64_t bytes);

} // namespace tilanux::recovery
