// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace tilanux::accounts {

// The one password hashing of a new account, shared by the Setup Assistant
// and System Settings. It yields the password as org.freedesktop.Accounts's
// SetPassword takes it: SHA-512 crypt(3) with a fresh random salt. There is no
// value when crypt(3) fails, so a caller never sets an unusable hash in place
// of a real password. The result holds no plain-text password; the caller
// still owns wiping the password it passed in.
std::optional<std::string> cryptPassword(std::string_view password);

} // namespace tilanux::accounts
