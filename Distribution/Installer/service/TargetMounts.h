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
    // The partitions' file systems at their places below the target.
    bool mountPartitions(const std::vector<TargetPartition>& partitions);
    // What programs run inside the target need: /proc, /sys, /dev, /run and,
    // when `efiVariables`, the firmware's variables for its boot entries.
    bool mountChrootFileSystems(bool efiVariables);
    // The last mounted first; lazily where a file system stays busy. False
    // when one could not be unmounted at all.
    bool unmountAll();

private:
    InstallationCommands& m_commands;
    std::vector<std::string> m_mountPoints;
};

// The indexes of the mount points in the order to mount them: each after the
// one it is inside, swap last.
std::vector<size_t> mountOrder(const std::vector<std::string>& mountPoints);
