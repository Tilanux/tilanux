// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <crypt.h>
#include <optional>
#include <string>

#include "tilanux/accounts/PasswordHash.h"

using namespace tilanux::accounts;

TEST(PasswordHash, PasswordsAreSha512WithAFreshSalt)
{
    const std::optional<std::string> first = cryptPassword("secret");
    const std::optional<std::string> second = cryptPassword("secret");
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    EXPECT_TRUE(first->starts_with("$6$"));
    // A fresh salt makes the same password hash differently each time.
    EXPECT_NE(*first, *second);
    // The hash verifies the password it was made from.
    crypt_data data = {};
    EXPECT_EQ(std::string(crypt_r("secret", first->c_str(), &data)), *first);
}
