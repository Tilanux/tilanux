// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// How the transaction hook reads the setup state: present is pending,
// absent is not, and a state that cannot be checked is neither.
#include "TransactionHook.h"

#include <gtest/gtest.h>

using namespace tilanux::recovery;

TEST(TransactionHookSetupState, PresentIsPendingAndAbsentIsNot)
{
    const auto present = setupPending("/proc/self/status");
    ASSERT_TRUE(present.ok()) << present.error();
    EXPECT_TRUE(present.value());

    const auto absent = setupPending("/nonexistent-tilanux-test/setup-pending");
    ASSERT_TRUE(absent.ok()) << absent.error();
    EXPECT_FALSE(absent.value());
}

TEST(TransactionHookSetupState, AnUncheckableStateIsAFailure)
{
    // ENOTDIR: a path component is a file. SetupState::isPending() answers
    // false here; the hook must not read that as "setup is complete".
    EXPECT_FALSE(setupPending("/proc/self/status/setup-pending").ok());
}
