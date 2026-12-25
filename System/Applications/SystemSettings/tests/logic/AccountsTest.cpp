// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "pages/accounts/AccountOrder.h"

using namespace tilanux;
using namespace settings;

// Password hashing moved to the Accounts framework; its test lives there, in
// Accounts/tests/PasswordHashTest.cpp.

TEST(Accounts, TheLoggedInAccountComesFirst)
{
    const auto make = [](int uid) {
        return std::make_shared<accounts::UserAccount>("/org/freedesktop/Accounts/User" + std::to_string(uid),
                                                       nullptr);
    };
    const std::vector<std::shared_ptr<accounts::UserAccount>> accounts {make(1001), make(1002), make(1000),
                                                                       make(1003)};
    std::vector<int64_t> uids;
    for (const auto& account : loggedInFirst(accounts, 1000))
        uids.push_back(account->userId());
    EXPECT_EQ(uids, (std::vector<int64_t> {1000, 1001, 1002, 1003}));
}
