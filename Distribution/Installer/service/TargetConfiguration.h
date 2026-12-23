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

// Makes the copied live system the installed machine's own: its file systems,
// name, time zone and language, a machine ID of its own, and the networks
// joined while trying the system.
bool configureTarget(InstallationCommands& commands, const installer::Options& options,
                     const std::vector<TargetPartition>& partitions);

// Sets the system below the root to start in the locale, once locale-gen
// has made it.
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

std::string hosts(const std::string& hostName);

// /etc/default/locale with the system's language set to the locale, such as
// "de_DE.UTF-8"; the variables of other categories stay.
std::string defaultLocale(std::string_view defaultLocaleFile, const std::string& locale);
// /etc/locale.gen with the locale's line in UTF-8 enabled, added when it is
// missing.
std::string localeGen(std::string_view localeGenFile, const std::string& locale);
