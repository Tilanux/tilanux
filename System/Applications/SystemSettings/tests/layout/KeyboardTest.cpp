// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include <gtest/gtest.h>

#include "pages/keyboard/Keyboard.h"
#include "tilanux/locale/KeyboardLayouts.h"
#include "PageTest.h"
#include "ui/Window.h"
#include "window/SettingsWindow.h"

using namespace tilanux::ui;
using namespace settings;
using settings::testing::windowRect;

TEST(KeyboardLayoutPage, TheListFillsThePageBelowTheSearch)
{
    if (tilanux::locale::keyboardLayouts().empty())
        GTEST_SKIP() << "no xkb rules file";
    SettingsWindow settingsWindow;
    Window& window = settingsWindow.window();
    window.setScale(1.5);
    window.resize({900, 610});
    settingsWindow.reveal();
    settingsWindow.switchToPage("keyboard");
    settingsWindow.pushPage("keyboardlayout");
    window.grab();

    // The list fills the page below the search field, with the page margins.
    const RectF search = windowRect(window, "keyboardlayout:search");
    const RectF list = windowRect(window, "keyboardlayout:list");
    EXPECT_EQ(search.x, 240);
    EXPECT_EQ(search.y, 52);
    EXPECT_EQ(list.y, search.y + search.height + 16);
    EXPECT_EQ(list.y + list.height, 610 - 24);
}
