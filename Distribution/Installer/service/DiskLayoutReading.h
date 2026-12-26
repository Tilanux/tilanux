// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "contracts/PartitionPlan.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The table and partitions of sfdisk --json, sizes in bytes; empty when the
// text is not sfdisk's.
std::optional<installer::DiskLayout> parseSfdisk(std::string_view json);

// Adds the file systems and labels of lsblk --json --bytes --output
// PATH,FSTYPE,LABEL to the partitions.
void addFileSystems(installer::DiskLayout& layout, std::string_view lsblkJson);

// Join one kernel device generation and the two read-only tool reports.
// An empty table is valid only for a confirmed unpartitioned device.
std::optional<installer::DiskLayout> diskSnapshot(const std::string& disk, uint64_t sequence,
                                                   const std::string& inventory, const std::string& table);

// Whether the disk as read now is still the disk the plan was reviewed on:
// the same kernel device generation, size and snapshot of its table and
// file systems. A layout without a snapshot was never reviewed, and a disk
// that cannot be read is not the reviewed one.
bool isReviewedLayout(const installer::DiskLayout& reviewed, const std::optional<installer::DiskLayout>& current);
uint64_t diskSequence(const std::string& disk, const std::string& sys = "/sys");

// The disk as it is now; a disk without a partition table has none and no
// partitions. Empty when the disk cannot be read.
std::optional<installer::DiskLayout> readLayout(const std::string& disk, const std::string& sys = "/sys");
