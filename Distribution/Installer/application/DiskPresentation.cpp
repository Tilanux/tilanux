// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "DiskPresentation.h"

#include "DestinationDiscovery.h"

#include <cstdio>
#include <iterator>

std::string formatSize(uint64_t bytes)
{
    static const char* const kUnits[] = {"B", "KB", "MB", "GB", "TB"};
    double value = double(bytes);
    size_t unit = 0;
    while (value >= 1000 && unit + 1 < std::size(kUnits)) {
        value /= 1000;
        ++unit;
    }
    char text[32];
    if (unit == 0 || value >= 100)
        std::snprintf(text, sizeof text, "%.0f\u00a0%s", value, kUnits[unit]);
    else
        std::snprintf(text, sizeof text, "%.1f\u00a0%s", value, kUnits[unit]);
    return text;
}

std::string diskName(const DiskInfo& disk)
{
    return disk.model.empty() ? disk.path : disk.model;
}

const char* diskIcon(const DiskInfo& disk)
{
    return disk.removable ? "drive-harddisk-usb" : "drive-harddisk";
}
