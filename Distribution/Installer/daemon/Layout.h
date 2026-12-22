// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "common/Partitioning.h"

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

uint64_t diskSequence(const std::string& disk, const std::string& sys = "/sys");

// The disk as it is now; a disk without a partition table has none and no
// partitions. Empty when the disk cannot be read.
std::optional<installer::DiskLayout> readLayout(const std::string& disk, const std::string& sys = "/sys");

// The file systems of installer::fileSystems() whose tools are installed.
std::vector<std::string> availableFileSystems();

// The program that makes the file system, with its arguments before the device.
std::vector<std::string> mkfsCommand(const std::string& fsType, const std::string& label);
