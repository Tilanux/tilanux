// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <string>

namespace dm {

// The local account databases, as files: AccountsService creates accounts
// in them, and tests substitute their own.
struct AccountDatabases {
    std::string passwd;
    std::string shadow;
    std::string shells;
};

enum class UsableAccount {
    Found,
    None,
    // A database could not be opened; nothing can be concluded.
    Unreadable,
};

// Whether at least one regular account can log in with a password: a passwd
// entry with 1000 <= UID < 65534 and a login shell listed in `shells` (never
// nologin or false), whose shadow entry holds a password that is neither empty
// nor locked ("!" or "*"). Reading the shadow database needs root. Nothing
// read is logged or kept.
UsableAccount findUsableRegularAccount(const AccountDatabases &databases);

} // namespace dm
