// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "TargetPreparation.h"

#include "InstallationCommands.h"
#include "StorageDeviceDiscovery.h"

#include "base/File.h"
#include "base/Strings.h"

#include <algorithm>
#include <optional>
#include <vector>

namespace file = tilanux::base::file;
namespace strings = tilanux::base::strings;

bool releaseDestination(InstallationCommands& commands, const std::string& disk)
{
    const auto onDisk = [&disk](const std::string& device) { return isOnDisk(device, disk); };

    if (const std::optional<std::string> swaps = file::read("/proc/swaps")) {
        for (const std::string& line : strings::split(*swaps, '\n')) {
            const std::vector<std::string> fields = strings::splitWhitespace(line);
            if (!fields.empty() && onDisk(fields[0]) && !commands.exec({"swapoff", fields[0]}))
                return false;
        }
    }

    std::vector<std::string> mountPoints;
    if (const std::optional<std::string> mounts = file::read("/proc/self/mounts")) {
        for (const std::string& line : strings::split(*mounts, '\n')) {
            const std::vector<std::string> fields = strings::splitWhitespace(line);
            if (fields.size() > 1 && onDisk(fields[0]))
                mountPoints.push_back(strings::replaceAll(fields[1], "\\040", " "));
        }
    }
    // Inner mounts first.
    std::sort(mountPoints.begin(), mountPoints.end(),
              [](const std::string& a, const std::string& b) { return a.size() > b.size(); });
    for (const std::string& mountPoint : mountPoints) {
        if (!commands.exec({"umount", mountPoint}))
            return false;
    }
    return true;
}
