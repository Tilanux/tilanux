// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The session's roles: their names round-trip, and only the Setup role hosts
// a program of its own, the Setup Assistant.

#include <gtest/gtest.h>

#include "SessionRole.h"

TEST(SessionRoleTest, NamesRoundTrip)
{
    for (const SessionRole role : {SessionRole::Desktop, SessionRole::Login, SessionRole::Installation,
                                   SessionRole::Setup})
        EXPECT_EQ(parseSessionRole(sessionRoleName(role)), role);
    EXPECT_FALSE(parseSessionRole("live"));
}

TEST(SessionRoleTest, OnlyTheSetupRoleHostsTheSetupAssistant)
{
    EXPECT_EQ(sessionRoleProgram(SessionRole::Setup), std::string_view("tilanux-setup-assistant"));
    EXPECT_FALSE(sessionRoleProgram(SessionRole::Desktop));
    EXPECT_FALSE(sessionRoleProgram(SessionRole::Login));
    EXPECT_FALSE(sessionRoleProgram(SessionRole::Installation));
}
