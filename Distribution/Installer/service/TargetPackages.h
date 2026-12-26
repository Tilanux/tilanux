// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <string_view>
#include <vector>

class InstallationCommands;
class TargetMounts;

// Installs the packages into the target from the medium's offline pool, its
// only package source for the purpose; nothing is downloaded (9.10). The pool
// is bound into the target's /run for it, and its source and package lists
// stay there, so that none of them is left in the installed system. A pool
// that is missing is a defective medium.
bool installFromOfflinePool(InstallationCommands& commands, TargetMounts& mounts, const std::string& pool,
                            const std::vector<std::string>& packages);

// The VERSION_CODENAME of an os-release file.
std::string codename(std::string_view osRelease);
