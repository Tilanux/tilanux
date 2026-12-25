// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "PartitionCreation.h"

#include <string>
#include <string_view>
#include <vector>

namespace installer {
struct Options;
}

class InstallationCommands;

// Makes the extracted system the installed machine's own: its file systems and
// a machine ID of its own. It writes no account, host name, time zone, locale
// or keyboard of the installation environment into the target; those are the
// Setup Assistant's, in the installed system (8.2, 8.4).
bool configureTarget(InstallationCommands& commands, const installer::Options& options,
                     const std::vector<TargetPartition>& partitions);

// Sets the system below the root to start in the locale, once locale-gen has
// made it. The installer no longer calls this; the installed system's own
// tooling configures the locale. Kept for that tooling and its tests.
bool writeLanguage(const std::string& root, const std::string& locale);

// One file system the installed system mounts, or swaps to.
struct FileSystemMount
{
    std::string uuid;
    // A directory, or installer::kMountSwap.
    std::string mountPoint;
    std::string fsType;
};

// The mounts by UUID, the root first.
std::string fstab(const std::vector<FileSystemMount>& mounts);

// /etc/default/locale with the system's language set to the locale, such as
// "de_DE.UTF-8"; the variables of other categories stay.
std::string defaultLocale(std::string_view defaultLocaleFile, const std::string& locale);
// /etc/locale.gen with the locale's line in UTF-8 enabled, added when it is
// missing.
std::string localeGen(std::string_view localeGenFile, const std::string& locale);
