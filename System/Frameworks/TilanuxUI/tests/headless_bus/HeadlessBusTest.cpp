// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <string>

#include "base/DBus.h"
#include "ui/Application.h"
#include "ui/Appearance.h"
#include "ui/FileChooser.h"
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

TEST(HeadlessSessionBusTest, RegisteredInstanceRoutesLaunchAndQuitUntilIdentityChanges)
{
    namespace bus = base::dbus;
    auto* app = ui::Application::instance();
    auto client = bus::Connection::open(bus::Connection::Bus::Session, &app->loop());
    ASSERT_TRUE(client);
    const auto previous = app->applicationId();
    app->setApplicationId("tilanux-test");
    ASSERT_TRUE(app->publishInstance());
    const std::string service = "org.tilanux.Application.tilanux_test";
    bus::Proxy proxy(client.get(), service, "/org/tilanux/Application", "org.tilanux.Application");
    const std::vector<std::string> paths{"/tmp/a b", "/tmp/c"};
    std::vector<std::string> opened;
    std::string token;
    int quits = 0;
    auto launch = app->launchRequested.connect([&](const auto& files, const std::string& activation) {
        opened = files;
        token = activation;
    });
    auto quit = app->quitRequested.connect([&] { ++quits; });
    ASSERT_TRUE(proxy.send("Launch", paths, std::string("activation")));
    ASSERT_TRUE(proxy.send("Quit"));
    ASSERT_TRUE(ui::TestDriver::waitFor([&] { return quits == 1; }));
    EXPECT_EQ(opened, paths);
    EXPECT_EQ(token, "activation");
    app->setApplicationId(previous);
    EXPECT_TRUE(client->requestName(service));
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

TEST(HeadlessSessionBusTest, PortalRequestsAreIndependentAndCancelWithTheirParents)
{
    namespace bus = base::dbus;
    auto* app = ui::Application::instance();
    auto service = bus::Connection::open(bus::Connection::Bus::Session, &app->loop());
    ASSERT_TRUE(service);
    std::vector<std::unique_ptr<bus::Object>> requests;
    std::vector<size_t> closed;
    bus::Object portal(service.get(), "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser");
    portal.addMethod("OpenFile", [&](const std::string&, const std::string&, const bus::VariantMap& options) {
        const auto index = requests.size();
        const auto token = options.at("handle_token").value<std::string>();
        std::string sender = app->sessionBus()->uniqueName().substr(1);
        std::replace(sender.begin(), sender.end(), '.', '_');
        const std::string path = "/org/freedesktop/portal/desktop/request/" + sender + "/" + token;
        auto request = std::make_unique<bus::Object>(service.get(), path, "org.freedesktop.portal.Request");
        request->addMethod("Close", [&, index] { closed.push_back(index); });
        request->addSignal("Response", "ua{sv}");
        EXPECT_TRUE(request->publish());
        requests.push_back(std::move(request));
        return bus::ObjectPath{path};
    });
    ASSERT_TRUE(portal.publish());
    ASSERT_TRUE(service->requestName("org.freedesktop.portal.Desktop"));
    auto parent = std::make_unique<ui::Window>();
    ui::FileChooser first(parent.get());
    ui::FileChooser second;
    std::vector<std::string> paths;
    first.onAccepted = [](const auto&, const auto&) { ADD_FAILURE() << "Cancelled request returned a path"; };
    second.onAccepted = [&](const auto& files, const auto&) { paths = files; };
    first.open();
    second.open();
    ASSERT_TRUE(ui::TestDriver::waitFor([&] { return requests.size() == 2; }));
    parent.reset();
    ASSERT_TRUE(ui::TestDriver::waitFor([&] { return closed.size() == 1; }));
    EXPECT_EQ(closed.front(), 0u);
    EXPECT_FALSE(first.isOpen());
    EXPECT_TRUE(second.isOpen());
    bus::VariantMap response{{"uris", bus::Variant(std::vector<std::string>{"file:///tmp/a%20b"})}};
    ASSERT_TRUE(requests[1]->emitSignal("Response", uint32_t(0), response));
    ASSERT_TRUE(ui::TestDriver::waitFor([&] { return !second.isOpen(); }));
    EXPECT_EQ(paths, std::vector<std::string>{"/tmp/a b"});
}

int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    ui::Application::setHeadlessSessionBus(true);
    ui::Application application(argc, argv, ui::Application::Platform::Headless);
    return RUN_ALL_TESTS();
}
