// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace tilanux::accounts {

// The one validation of a new account, shared by the installer and System
// Settings. It judges only names and passwords for creating an account, never
// existing accounts; each caller keeps its own way of creating it, and the
// creating mechanism stays authoritative for duplicates and authorization.

// useradd's limit for a login name.
inline constexpr size_t kMaximumUserNameLength = 32;

enum class UserNameProblem {
    None,
    Empty,
    TooLong,
    // Not a lower-case ASCII letter or "_" first.
    InvalidStart,
    // Other than lower-case ASCII letters, digits, "-" and "_".
    InvalidCharacters,
    // Reserved for the system; see checkNewUserName.
    Reserved,
};

enum class PasswordProblem {
    None,
    Empty,
    // A C string, as crypt and PAM take it, would end there.
    NullCharacter,
    // Only from checkOfflineInstallationPassword: chpasswd's field or line
    // separator.
    OfflineInstallationSeparator,
};

// The account databases that reserve names.
struct AccountDatabase
{
    std::string passwd = "/etc/passwd";
    std::string group = "/etc/group";
};

// A login name useradd takes with its default rules, lower case only, that
// the system does not reserve: root and nobody, a system account (UID below
// 1000, or 65534) in `database.passwd`, or a system group (GID below 1000, or
// 65534) in `database.group`, which useradd's user private group would clash
// with. Unreadable databases reserve every name.
UserNameProblem checkNewUserName(std::string_view name, const AccountDatabase& database = {});

// The requirements of every new account's password.
PasswordProblem checkNewPassword(std::string_view password);

// checkNewPassword, plus the restriction of the installer's offline account
// creation, which writes "name:password\n" to chpasswd in the target. Only
// the installer applies it.
PasswordProblem checkOfflineInstallationPassword(std::string_view password);

// One label of a host name: letters, digits and inner hyphens.
bool isValidHostName(std::string_view name);
// The first word of the full name in lower case, when it is plain ASCII and
// a well-formed user name; empty otherwise.
std::string suggestedUserName(std::string_view fullName);
std::string suggestedHostName(std::string_view userName);

} // namespace tilanux::accounts
