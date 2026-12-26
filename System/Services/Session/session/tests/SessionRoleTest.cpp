// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The session's roles: their names round-trip, and only the Setup role's
// compositor hands a login over, so only it is given the greeter socket.

#include <gtest/gtest.h>

#include "SessionRole.h"

TEST(SessionRoleTest, NamesRoundTrip)
{
    for (const SessionRole role : {SessionRole::Desktop, SessionRole::Login, SessionRole::Installation,
                                   SessionRole::Setup})
        EXPECT_EQ(parseSessionRole(sessionRoleName(role)), role);
    EXPECT_FALSE(parseSessionRole("live"));
}

TEST(SessionRoleTest, OnlyTheSetupRoleHandsALoginOver)
{
    EXPECT_TRUE(roleHandsOffSession(SessionRole::Setup));
    EXPECT_FALSE(roleHandsOffSession(SessionRole::Desktop));
    EXPECT_FALSE(roleHandsOffSession(SessionRole::Login));
    EXPECT_FALSE(roleHandsOffSession(SessionRole::Installation));
}
