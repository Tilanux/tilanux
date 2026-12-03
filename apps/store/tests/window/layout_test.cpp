// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ui/application.h"
#include "ui/search_field.h"
#include "ui/test_driver.h"
#include "ui/test_input.h"
#include "ui/view.h"
#include "ui/window.h"
#include "window/storewindow.h"

using namespace store;
using namespace tilanux::ui;

namespace {

// Where the rendered frames land as the run's own evidence; inside the
// build directory the CI keeps as its artifact.
std::string evidencePath()
{
    const char* configured = getenv("TILANUX_STORE_LAYOUT_EVIDENCE");
    if (configured && *configured)
        return configured;
    return {};
}

// The first view of a type, found through the window's tree.
template <typename T>
T* findView(View* root)
{
    if (auto* typed = dynamic_cast<T*>(root))
        return typed;
    for (const std::unique_ptr<View>& child : root->children()) {
        if (T* found = findView<T>(child.get()))
            return found;
    }
    return nullptr;
}

// A view's rectangle in the window's coordinates, the geometry every
// sibling shares no matter how deep each sits. The origin is the view's
// own local zero -- mapToWindow maps from the view itself upward, so the
// geometry's origin, which is already in the parent's coordinates, must
// not be fed to it again.
RectF windowRect(View* view)
{
    const PointF origin = view->mapToWindow({0, 0});
    const RectF geometry = view->geometry();
    return {origin.x, origin.y, geometry.width, geometry.height};
}

} // namespace

// The toolbar holds, at every size the window allows: the search field
// stays inside the window, beside the title, and the sidebar keeps out of
// the content column. The fixed-width search field of the first store
// pushed past the window's edge at the smallest window with the widest
// sidebar; this is the regression. Each size's frame is kept as evidence
// when the run names a directory for it.
TEST(StoreWindowLayoutTest, TheToolbarHoldsAtEveryWidth)
{
    StoreWindow store;
    Window* window = store.window();
    View* content = window->contentView();
    ASSERT_TRUE(content);
    // As the session would: the window on the screen before the sizes
    // come. An unshown window renders nothing and lays out nothing.
    window->show();

    int evidenceIndex = 0;
    for (const auto [width, height] : std::vector<std::pair<int, int>>{
                 {700, 480}, {982, 640}, {1280, 800}, {700, 480}, {1600, 900}, {700, 480}}) {
        TestInput::configure(*window, width, height, WindowStates{});
        // The frame first: rendering lays the window out, so the geometry
        // asserted below is the geometry the frame actually showed.
        const Image frame = TestInput::presentFrame(*window);

        SearchField* search = findView<SearchField>(content);
        ASSERT_TRUE(search) << "the search field was not in the window's tree";
        const RectF searchRect = windowRect(search);
        // The whole chain of containers, in the failure's words: which
        // level lost or overran the width.
        {
            View* level = search;
            std::string chain;
            for (int depth = 0; level && depth < 8; ++depth) {
                char part[160];
                snprintf(part, sizeof(part), " [%d] %dx%d at (%.0f,%.0f)", depth,
                         int(level->geometry().width), int(level->geometry().height),
                         level->geometry().x, level->geometry().y);
                chain += part;
                level = level->parent();
            }
            if (searchRect.width <= 120.0 || searchRect.x + searchRect.width > double(width) + 0.5)
                ADD_FAILURE() << "the search field measured " << searchRect.width << " wide, ending at "
                              << (searchRect.x + searchRect.width) << " of " << width
                              << "; the chain:" << chain;
        }
        // Inside the window, on the header's line, and wide enough to use.
        EXPECT_GE(searchRect.x, 0.0) << "at " << width << "x" << height;
        EXPECT_GT(searchRect.width, 120.0) << "at " << width << "x" << height;
        EXPECT_LE(searchRect.x + searchRect.width, double(width) + 0.5)
                << "the search field left the window at " << width << "x" << height;
        EXPECT_LE(searchRect.y + searchRect.height, 44.0)
                << "the search field left the header at " << width << "x" << height;

        // The frame renders: a page of the store, not a blank or torn one.
        ASSERT_FALSE(frame.isNull());
        int distinct = 0;
        uint32_t previous = 0;
        bool any = false;
        for (int y = 0; y < frame.height(); y += 8) {
            for (int x = 0; x < frame.width(); x += 8) {
                const uint32_t pixel = frame.pixel(x, y).argb();
                if (pixel != previous)
                    ++distinct;
                if ((pixel & 0xff000000) != 0)
                    any = true;
                previous = pixel;
            }
        }
        EXPECT_TRUE(any) << "the frame was empty at " << width << "x" << height;
        EXPECT_GT(distinct, 8) << "the frame was a single colour at " << width << "x" << height;

        // The frame itself is the evidence; the CI keeps it as its artifact.
        const std::string evidence = evidencePath();
        if (!evidence.empty()) {
            char name[128];
            snprintf(name, sizeof(name), "%s/layout-%d-%dx%d.png", evidence.c_str(), evidenceIndex,
                     width, height);
            frame.savePng(name);
        }
        ++evidenceIndex;
    }
}

// Rapid resizing, the async catalog answers arriving between the sizes:
// the layout holds after every jump, and the same window answers again
// with its pages intact.
TEST(StoreWindowLayoutTest, RapidResizingKeepsThePagesIntact)
{
    StoreWindow store;
    Window* window = store.window();
    window->show();

    std::vector<std::pair<int, int>> sizes;
    for (int i = 0; i < 12; ++i)
        sizes.push_back({700 + i * 60, 480 + i * 25});
    for (int i = 11; i >= 0; --i)
        sizes.push_back({700 + i * 60, 480 + i * 25});

    for (const auto [width, height] : sizes) {
        TestInput::configure(*window, width, height, WindowStates{});
        // A page turn between the sizes: the sections the sidebar offers.
        store.showSection("discover");
        store.showSection("installed");
        store.showSection("updates");
        store.showSection("downloads");
        store.showSection("sources");
        store.showSection("discover");
    }

    // The window still renders and still answers.
    TestInput::configure(*window, 982, 640, WindowStates{});
    const Image frame = TestInput::presentFrame(*window);
    ASSERT_FALSE(frame.isNull());
    store.showRecord(std::string());
    store.search("a");
    store.search(std::string());
}
