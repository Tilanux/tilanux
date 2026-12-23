// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <string_view>

namespace tilanux::accounts {

// The account rules shared by the installer and the running system's account
// configuration. They only judge names and passwords; each caller keeps its
// own way of creating the account.

// A name the running system's /etc/passwd gives a system account (UID below
// 1000, or nobody), or any name when the file cannot be read.
bool isSystemAccount(const std::string& name);
// Not empty, without the field and line separators of chpasswd's input.
bool isValidPassword(std::string_view password);
// A login name useradd takes with its default rules, lower case only.
bool isValidUserName(std::string_view name);
// One label of a host name: letters, digits and inner hyphens.
bool isValidHostName(std::string_view name);
// The first word of the full name in lower case, when it is plain ASCII;
// empty otherwise.
std::string suggestedUserName(std::string_view fullName);
std::string suggestedHostName(std::string_view userName);

} // namespace tilanux::accounts
