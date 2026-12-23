// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "tilanux/accounts/AccountValidation.h"

#include <string>
#include <string_view>
#include <vector>

namespace installer {
struct Options;
}

class InstallationCommands;

// Why the account of the options cannot be created offline, as the request's
// error; empty when it can. The live system's databases reserve the names, as
// the target is made from its image.
std::string accountProblem(const installer::Options& options,
                           const tilanux::accounts::AccountDatabase& database = {});

// The first user of the installed system, with its password, its groups and
// an account picture.
bool createAccount(InstallationCommands& commands, const installer::Options& options);

// The groups of `wanted` that the group file lists, in order.
std::vector<std::string> existingGroups(std::string_view groupFile, const std::vector<std::string>& wanted);

// AccountsService's file for an account whose picture is the icon.
std::string accountsServiceUser(const std::string& icon);

// The groups a new user joins when the system has them.
const std::vector<std::string>& userGroups();
