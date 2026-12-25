// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <string>
#include <thread>

#include "base/EventLoop.h"
#include "tilanux/hostname/Hostname.h"

using namespace tilanux;
using namespace tilanux::base;
using namespace tilanux::base::dbus;
using namespace std::chrono_literals;

namespace {

// org.freedesktop.hostname1 on the session bus, on a thread of its own.
class FakeHostnamed
{
public:
    FakeHostnamed()
    {
        std::promise<bool> ready;
        m_thread = std::thread([this, &ready] { run(ready); });
        m_ready = ready.get_future().get();
    }
    ~FakeHostnamed()
    {
        m_handle.post([this] { m_loop->quit(); });
        m_thread.join();
    }

    bool isReady() const { return m_ready; }
    bool askedInteractively() const { return m_interactive; }
    std::string lastStatic() const { return m_static; }
    bool wasCalled() const { return m_called; }

private:
    void run(std::promise<bool>& ready)
    {
        EventLoop loop;
        m_loop = &loop;
        m_handle = loop.handle();
        std::unique_ptr<Connection> connection = Connection::open(Connection::Bus::Session, &loop);
        if (!connection || !connection->requestName("org.freedesktop.hostname1")) {
            ready.set_value(false);
            return;
        }
        Object object(connection.get(), "/org/freedesktop/hostname1", "org.freedesktop.hostname1");
        object.addProperty("StaticHostname", [this] { return m_static; });
        object.addProperty("Hostname", [this] { return m_static; });
        object.addMethod("SetStaticHostname", "sb", "", [this, &object](MethodCall& call) {
            std::string name;
            bool interactive = false;
            call.read(name, interactive);
            m_interactive = call.message().allowsInteractiveAuthorization();
            m_called = true;
            if (name == "taken") {
                call.replyError("org.freedesktop.hostname1.Error", "Host name already in use");
                return;
            }
            m_static = name;
            call.reply();
            object.emitPropertiesChanged({"StaticHostname", "Hostname"});
        });
        ready.set_value(object.publish());
        loop.run();
    }

    std::thread m_thread;
    EventLoop* m_loop = nullptr;
    LoopHandle m_handle;
    std::string m_static = "tilanux";
    std::atomic<bool> m_interactive = false;
    std::atomic<bool> m_called = false;
    bool m_ready = false;
};

class HostnameTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!Connection::session(&m_loop))
            GTEST_SKIP() << "No session bus; run the tests in dbus-run-session";
        m_service = std::make_unique<FakeHostnamed>();
        ASSERT_TRUE(m_service->isReady());
    }

    bool waitFor(const std::function<bool()>& condition)
    {
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline)
                return false;
            const int timer = m_loop.startTimer(5ms, false, [this] { m_loop.quit(); });
            m_loop.run();
            m_loop.stopTimer(timer);
        }
        return true;
    }

    EventLoop m_loop;
    std::unique_ptr<FakeHostnamed> m_service;
};

} // namespace

TEST_F(HostnameTest, ReadsTheStaticHostnameAtOnce)
{
    hostname::Hostname hostnamed(Connection::session(&m_loop));
    ASSERT_TRUE(hostnamed.isAvailable());
    EXPECT_EQ(hostnamed.staticHostname(), "tilanux");
}

TEST_F(HostnameTest, SetsAValidHostname)
{
    hostname::Hostname hostnamed(Connection::session(&m_loop));
    std::string error = "unset";
    hostnamed.setStaticHostname("reion-pc", [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "");
    EXPECT_EQ(hostnamed.staticHostname(), "reion-pc");
    EXPECT_EQ(m_service->lastStatic(), "reion-pc");
    EXPECT_TRUE(m_service->askedInteractively());
}

TEST_F(HostnameTest, RejectsAnInvalidHostnameWithoutReachingTheService)
{
    hostname::Hostname hostnamed(Connection::session(&m_loop));
    std::string error = "unset";
    hostnamed.setStaticHostname("my.pc", [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());
    EXPECT_NE(error, "unset");

    error = "unset";
    hostnamed.setStaticHostname("-pc", [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());

    error = "unset";
    hostnamed.setStaticHostname("", [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());

    // Nothing above reached the service.
    EXPECT_FALSE(m_service->wasCalled());
}

TEST_F(HostnameTest, ReportsTheServiceError)
{
    hostname::Hostname hostnamed(Connection::session(&m_loop));
    std::string error = "unset";
    hostnamed.setStaticHostname("taken", [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "Host name already in use");
}
