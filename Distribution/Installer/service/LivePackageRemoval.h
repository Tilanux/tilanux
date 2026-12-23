// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

class InstallationCommands;

// Purges the live system's own packages from the installed system and
// removes what live-boot leaves in /usr/lib/live.
bool removeLivePackages(InstallationCommands& commands);

// The packages only a live system needs.
const std::vector<std::string>& livePackages();
