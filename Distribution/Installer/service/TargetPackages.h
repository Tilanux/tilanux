// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

class InstallationCommands;
class TargetMounts;

// The packages of the list that the installed system has; empty when dpkg
// cannot be asked, with the reason as the commands' error.
std::optional<std::vector<std::string>> installedInTarget(InstallationCommands& commands,
                                                          const std::vector<std::string>& packages);
// The packages of the list that the installed system lacks; empty when dpkg
// cannot be asked.
std::optional<std::vector<std::string>> missingPackages(InstallationCommands& commands,
                                                        const std::vector<std::string>& packages);

// The medium carries the packages the live system lacks, as a repository of
// its own; nothing is downloaded. The medium is bound into the target for it.
bool installPackagesFromMedium(InstallationCommands& commands, TargetMounts& mounts, const std::string& medium,
                               const std::vector<std::string>& packages);

// The installed packages of dpkg-query -W -f '${db:Status-Abbrev} ${Package}\n'.
std::vector<std::string> installedPackages(std::string_view dpkgQueryOutput);

// The VERSION_CODENAME of an os-release file.
std::string codename(std::string_view osRelease);
