// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <string>

struct DiskInfo;

// "476.9 GB", in powers of ten as disks are sold; a line never breaks before
// the unit.
std::string formatSize(uint64_t bytes);

std::string diskName(const DiskInfo& disk);
const char* diskIcon(const DiskInfo& disk);
