// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "PartitionCreation.h"

#include <cstddef>
#include <string>
#include <vector>

class InstallationCommands;

// One place the installed system mounts a file system, or swaps to: a whole
// partition, or a Btrfs subvolume of one by name.
struct TargetFileSystem
{
    std::string device;
    // A directory, or installer::kMountSwap.
    std::string mountPoint;
    std::string fsType;
    // Empty for a whole partition.
    std::string subvolume;

    bool operator==(const TargetFileSystem&) const = default;
};

// What the partitions are mounted as: each partition with subvolumes as one
// entry per subvolume, every other one as itself. The target is mounted from
// these, and the installed system's fstab must list the same.
std::vector<TargetFileSystem> targetFileSystems(const std::vector<TargetPartition>& partitions);

// mount's arguments before the mount point for the file system: the device,
// and for a subvolume its type and the subvolume by name.
std::vector<std::string> mountArguments(const TargetFileSystem& fileSystem);

// The file systems mounted below the installation's target, in the order
// they were mounted, so that they can be unmounted again.
class TargetMounts
{
public:
    // `commands` must outlive the mounts: the destructor unmounts through it.
    explicit TargetMounts(InstallationCommands& commands);
    // Unmounts whatever is still mounted, on every way out of an installation.
    ~TargetMounts();

    TargetMounts(const TargetMounts&) = delete;
    TargetMounts& operator=(const TargetMounts&) = delete;

    // mount with the arguments, onto the mount point.
    bool mount(std::vector<std::string> arguments, const std::string& mountPoint);
    // The last mount, which must be done with; false, and still listed for
    // unmountAll(), when it cannot be unmounted.
    bool unmountLast();
    // The partitions' targetFileSystems() at their places below the target.
    bool mountPartitions(const std::vector<TargetPartition>& partitions);
    // What programs run inside the target need: /proc, /sys, /dev, /run and,
    // when `efiVariables`, the firmware's variables for its boot entries.
    bool mountChrootFileSystems(bool efiVariables);
    // The last mounted first; one that stays busy is detached lazily, so the
    // rest can be unmounted, and makes the result false with the reason as
    // the commands' error: a file system still in use is not unmounted.
    bool unmountAll();

private:
    InstallationCommands& m_commands;
    std::vector<std::string> m_mountPoints;
};

// The indexes of the mount points in the order to mount them: each after the
// one it is inside, swap last.
std::vector<size_t> mountOrder(const std::vector<std::string>& mountPoints);
