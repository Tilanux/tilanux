// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>

class InstallationCommands;

// Nothing on the disk may stay in use before it is partitioned: stops the
// live session's swapping to it and unmounts what it mounted from it.
bool releaseDestination(InstallationCommands& commands, const std::string& disk);
