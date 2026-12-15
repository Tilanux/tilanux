// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <memory>

#include "Pagetest.h"
#include "ui/Layout.h"
#include "platform/TestInput.h"
#include "ui/Theme.h"
#include "window/Pagelist.h"
#include "window/Sidebar.h"
#include "ui/Window.h"
#include "widgets/Card.h"
#include "widgets/ListRow.h"
#include "window/SettingsWindow.h"

using namespace tilanux::ui;
using namespace settings;
using settings::testing::isHidden;
using settings::testing::windowRect;

TEST(Foundation, SidebarLinesUpWithTheMetrics)
{
    SettingsWindow settingsWindow;
    Window& window = settingsWindow.window();
    window.setScale(1.5);
    window.resize({900, 610});
    settingsWindow.reveal();
    window.grab();
    const RectF search = windowRect(window, "sidebar:search");
    EXPECT_EQ(search.x, 12);
    EXPECT_EQ(search.y, 48);
    EXPECT_EQ(search.width, 192);
    EXPECT_EQ(search.height, 28);
    // Wi-Fi opens first, inset by the sidebar margin.
    const RectF wifi = windowRect(window, "sidebar:wlan");
    EXPECT_EQ(wifi.x, 12);
    EXPECT_EQ(wifi.width, 192);
    EXPECT_EQ(wifi.height, 28);
    const RectF page = windowRect(window, "page:wlan");
    EXPECT_EQ(page.x, 216);
    EXPECT_EQ(page.width, 684);
}

TEST(Foundation, SidebarRepaintsThePreviousAndCurrentLabels)
{
    const PageInfo first{.id = "first", .title = "Network", .group = 1};
    const PageInfo second{.id = "second", .title = "Display", .group = 1};
    Window window;
    window.setScale(1.5);
    window.resize({216, 400});
    auto content = std::make_unique<Sidebar>();
    auto* sidebar = content.get();
    sidebar->setEntries({&first, &second});
    sidebar->setCurrent("first", "first");
    window.setContentView(std::move(content));
    window.show();
    TestInput::configure(window, 216, 400, {.activated = true});
    const auto before = window.grab();
    const auto one = windowRect(window, "sidebar:first");
    const auto two = windowRect(window, "sidebar:second");
    ASSERT_GT(one.width, 100);
    ASSERT_GT(two.width, 100);
    sidebar->setCurrent("second", "second");
    const auto after = window.grab();

    const auto closest = [&](const Image& image, RectF row, Color ink) {
        int best = 765;
        for (int y = int(row.y * 1.5); y < int(row.bottom() * 1.5); ++y) {
            for (int x = int((row.x + 32) * 1.5); x < int((row.x + 90) * 1.5); ++x) {
                const auto pixel = image.pixel(x, y);
                best = std::min(best, std::abs(pixel.r - ink.r) + std::abs(pixel.g - ink.g) + std::abs(pixel.b - ink.b));
            }
        }
        return best;
    };
    const auto& theme = Theme::current();
    EXPECT_LT(closest(before, one, theme.highlightedText), 65);
    EXPECT_LT(closest(before, two, theme.text), 65);
    EXPECT_LT(closest(after, one, theme.text), 65);
    EXPECT_LT(closest(after, two, theme.highlightedText), 65);
}

TEST(ListRow, KeepsTheRowHeights)
{
    Window window;
    window.setScale(1.5);
    window.resize({400, 300});
    // At its own height, as a page column holds it.
    auto page = std::make_unique<Column>();
    Card* card = page->addChild<Card>(Card::Style::List);
    ListRow* plain = card->addChild<ListRow>("Plain");
    plain->setName("plain");
    InfoRow* empty = card->addChild<InfoRow>("Empty", "");
    empty->setName("empty");
    InfoRow* info = card->addChild<InfoRow>("Info", "Value");
    info->setName("info");
    window.setContentView(std::move(page));
    window.show();
    window.grab();
    EXPECT_EQ(windowRect(window, "plain").height, 38);
    EXPECT_TRUE(isHidden(window, "empty"));
    EXPECT_EQ(windowRect(window, "info").y, 38);
}
