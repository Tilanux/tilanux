// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "contracts/PartitionPlan.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class InstallationCommands;
class TargetMounts;

// A partition the installed system mounts or swaps to.
struct TargetPartition
{
    std::string device;
    std::string mountPoint;
    std::string fsType;
    bool format = false;
    // The plan's Btrfs subvolumes: when there are any, the partition is
    // mounted only through them, each at its own mount point, and never
    // from its top level.
    std::vector<installer::BtrfsSubvolume> subvolumes;
};

// Writes the plan's partition table changes to the disk, then finds the
// planned partitions again in the table as written and as the kernel sees
// it. Empty when a change fails or the result differs from the plan.
std::optional<std::vector<TargetPartition>> createPartitions(InstallationCommands& commands, const std::string& disk,
                                                             const installer::PartitionPlan& plan);

// Every partition must have appeared; makes the file systems of those to be
// formatted and, in a new Btrfs file system, its subvolumes at the top level.
// The top level is mounted at the target only while they are created.
bool formatPartitions(InstallationCommands& commands, TargetMounts& mounts,
                      const std::vector<TargetPartition>& partitions);

// The EFI system partition is among those formatted, so nothing else boots
// from it.
bool formatsEfiSystemPartition(const std::vector<TargetPartition>& partitions);

// sfdisk --append's input for one partition, in sectors; GPT partitions get
// the name.
std::string newPartition(uint64_t startSector, uint64_t sizeSectors, const std::string& type, const std::string& name);

// The file systems of installer::fileSystems() whose tools are installed.
std::vector<std::string> availableFileSystems();

// The program that makes the file system, with its arguments before the device.
std::vector<std::string> mkfsCommand(const std::string& fsType, const std::string& label);
