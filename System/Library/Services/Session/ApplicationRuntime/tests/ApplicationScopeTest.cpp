// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "ApplicationScope.h"

#include <gtest/gtest.h>

TEST(ApplicationScope, namesFollowTheDesktopEntrySpecification)
{
    EXPECT_EQ(ApplicationScope::unitName("com.obsproject.Studio", 4242),
              "app-tilanux-com.obsproject.Studio-4242.scope");
    // Dashes must not be mistaken for the launcher and random separators.
    EXPECT_EQ(ApplicationScope::unitName("tilanux-filemanager", 7),
              "app-tilanux-tilanux\\x2dfilemanager-7.scope");
    EXPECT_EQ(ApplicationScope::unitName(".hidden app", 1),
              "app-tilanux-\\x2ehidden\\x20app-1.scope");
    EXPECT_EQ(ApplicationScope::unitName("org.gnome.Evolution-alarm-notify", 2437),
              "app-tilanux-org.gnome.Evolution\\x2dalarm\\x2dnotify-2437.scope");
}

TEST(ApplicationScope, unitNamesMatchOnlyTheirOwnProcess)
{
    EXPECT_TRUE(ApplicationScope::namesProcess(ApplicationScope::unitName("com.obsproject.Studio", 123), 123));
    EXPECT_TRUE(ApplicationScope::namesProcess(ApplicationScope::unitName("tilanux-filemanager", 123), 123));
    EXPECT_FALSE(ApplicationScope::namesProcess(ApplicationScope::unitName("com.obsproject.Studio", 9123), 123));
    EXPECT_FALSE(ApplicationScope::namesProcess(ApplicationScope::unitName("com.obsproject.Studio", 1234), 123));
    EXPECT_FALSE(ApplicationScope::namesProcess(ApplicationScope::unitName("com.obsproject.Studio", 123), 23));
    EXPECT_FALSE(ApplicationScope::namesProcess("app-tilanux-com.obsproject.Studio-0123.scope", 123));
    EXPECT_FALSE(ApplicationScope::namesProcess("app-tilanux-com.obsproject.Studio-123.service", 123));
    // Only the runtime's scopes, which always carry an app id.
    EXPECT_FALSE(ApplicationScope::namesProcess("app-gnome-org.gnome.Terminal-123.scope", 123));
    EXPECT_FALSE(ApplicationScope::namesProcess("app-tilanux--123.scope", 123));
    EXPECT_FALSE(ApplicationScope::namesProcess("app-tilanux-123.scope", 123));
    // A dash the escaping would have removed is a different unit.
    EXPECT_FALSE(ApplicationScope::namesProcess("app-tilanux-com.obsproject.Studio-9-123.scope", 123));
}
