// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "base/DBus.h"
#include "ui/Application.h"
#include "ui/Appearance.h"
#include "ui/TestDriver.h"
#include "ui/Window.h"

using namespace tilanux;

// A headless application asked for the session bus has the loop's shared
// connection, which reaches the bus the process was started on.
TEST(HeadlessSessionBusTest, TheApplicationHasTheSessionBus)
{
    ui::Application* application = ui::Application::instance();
    ASSERT_TRUE(application);
    base::dbus::Connection* bus = application->sessionBus();
    ASSERT_TRUE(bus);
    base::dbus::Message message =
            bus->newMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetId");
    const base::dbus::Reply reply = bus->call(message, std::chrono::seconds(5));
    std::string id;
    EXPECT_FALSE(reply.isError());
    EXPECT_TRUE(reply.read(id));
    EXPECT_FALSE(id.empty());
}

TEST(HeadlessSessionBusTest, VisibleWindowTracksAppearanceOwnerChanges)
{
    auto* application = ui::Application::instance();
    auto* bus = application->sessionBus();
    ASSERT_NE(bus, nullptr);
    ui::AppearanceSubscription subscription(bus, "/nonexistent/appearance.conf");
    ui::Window window;
    window.setContentView(std::make_unique<ui::View>());
    window.resize({200, 100});
    window.show();
    ASSERT_FALSE(window.effectiveDarkMode());
    for (int start = 0; start < 2; ++start) {
        {
            auto server = base::dbus::Connection::open(base::dbus::Connection::Bus::Session, &application->loop());
            ASSERT_TRUE(server);
            std::string font = "First";
            base::dbus::Object appearance(server.get(), "/org/tilanux/Services/Appearance",
                                          "org.tilanux.Services.Appearance");
            appearance.addProperty("isDarkMode", [] { return true; });
            appearance.addProperty("systemFixedFont", [&] { return font; });
            appearance.addSignal("systemFontChanged", "");
            ASSERT_TRUE(appearance.publish());
            ASSERT_TRUE(server->requestName("org.tilanux.Services"));
            ASSERT_TRUE(ui::TestDriver::waitFor([&] { return window.effectiveDarkMode(); }));
            EXPECT_EQ(ui::Theme::current().fixedFontFamily, "First");
            font = "Second";
            ASSERT_TRUE(appearance.emitSignal("systemFontChanged"));
            ASSERT_TRUE(ui::TestDriver::waitFor([] { return ui::Theme::current().fixedFontFamily == "Second"; }));
        }
        ASSERT_TRUE(ui::TestDriver::waitFor([&] { return !window.effectiveDarkMode(); }));
    }
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    ui::Application::setHeadlessSessionBus(true);
    ui::Application application(argc, argv, ui::Application::Platform::Headless);
    return RUN_ALL_TESTS();
}
