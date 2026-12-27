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
#include <mutex>
#include <thread>
#include <vector>

#include "base/EventLoop.h"
#include "tilanux/locale/Locale.h"

using namespace tilanux;
using namespace tilanux::base;
using namespace tilanux::base::dbus;
using namespace std::chrono_literals;

namespace {

// org.freedesktop.locale1, read-only as Debian keeps it, and
// org.tilanux.Locales, which writes what locale1 then reports, on the session
// bus, on a thread of their own.
class FakeLocaleServices
{
public:
    FakeLocaleServices()
    {
        std::promise<bool> ready;
        m_thread = std::thread([this, &ready] { run(ready); });
        m_ready = ready.get_future().get();
    }
    ~FakeLocaleServices()
    {
        m_handle.post([this] { m_loop->quit(); });
        m_thread.join();
    }

    bool isReady() const { return m_ready; }
    bool askedInteractively() const { return m_interactive; }
    bool localedWasAskedToWrite() const { return m_localedWrite; }
    std::vector<std::string> lastLocale() const
    {
        std::lock_guard lock(m_mutex);
        return m_locale;
    }
    std::string lastLayout() const
    {
        std::lock_guard lock(m_mutex);
        return m_layout;
    }
    std::string lastVariant() const
    {
        std::lock_guard lock(m_mutex);
        return m_variant;
    }

    // Another process set the keyboard: the files change and the service
    // announces it, as org.tilanux.Locales does.
    void changeKeyboardElsewhere(const std::string& layout)
    {
        m_handle.post([this, layout] {
            {
                std::lock_guard lock(m_mutex);
                m_layout = layout;
            }
            m_configuration->emitSignal("systemConfigurationChanged");
        });
    }

private:
    void run(std::promise<bool>& ready)
    {
        EventLoop loop;
        m_loop = &loop;
        m_handle = loop.handle();
        std::unique_ptr<Connection> connection = Connection::open(Connection::Bus::Session, &loop);
        if (!connection || !connection->requestName("org.freedesktop.locale1")
            || !connection->requestName("org.tilanux.Locales")) {
            ready.set_value(false);
            return;
        }
        Object localed(connection.get(), "/org/freedesktop/locale1", "org.freedesktop.locale1");
        localed.addProperty("Locale", [this] { return lastLocale(); });
        localed.addProperty("X11Layout", [this] { return lastLayout(); });
        localed.addProperty("X11Variant", [this] { return lastVariant(); });
        localed.addProperty("X11Model", [] { return std::string(); });
        localed.addProperty("X11Options", [] { return std::string(); });
        localed.addProperty("VConsoleKeymap", [] { return std::string(); });
        // Debian's D-Bus policy refuses these to everyone.
        for (const char* method : {"SetLocale", "SetX11Keyboard", "SetVConsoleKeyboard"}) {
            localed.addMethod(method, "", "", [this](MethodCall& call) {
                m_localedWrite = true;
                call.replyError("org.freedesktop.DBus.Error.AccessDenied", "Rejected send message");
            });
        }

        Object configuration(connection.get(), "/org/tilanux/Locales", "org.tilanux.Locales");
        m_configuration = &configuration;
        configuration.addSignal("systemConfigurationChanged", "");
        configuration.addMethod("setSystemLocale", "as", "", [this, &configuration](MethodCall& call) {
            std::vector<std::string> locale;
            call.read(locale);
            m_interactive = call.message().allowsInteractiveAuthorization();
            {
                std::lock_guard lock(m_mutex);
                m_locale = locale;
            }
            configuration.emitSignal("systemConfigurationChanged");
            call.reply();
        });
        configuration.addMethod("setSystemKeyboard", "ss", "", [this, &configuration](MethodCall& call) {
            std::string layout, variant;
            call.read(layout, variant);
            m_interactive = call.message().allowsInteractiveAuthorization();
            if (layout == "zz") {
                call.replyError("org.freedesktop.DBus.Error.InvalidArgs", "Not a keyboard layout of this system: zz");
                return;
            }
            {
                std::lock_guard lock(m_mutex);
                m_layout = layout;
                m_variant = variant;
            }
            configuration.emitSignal("systemConfigurationChanged");
            call.reply();
        });
        ready.set_value(localed.publish() && configuration.publish());
        loop.run();
        m_configuration = nullptr;
    }

    std::thread m_thread;
    EventLoop* m_loop = nullptr;
    LoopHandle m_handle;
    Object* m_configuration = nullptr;
    mutable std::mutex m_mutex;
    std::vector<std::string> m_locale{"LANG=en_SG.UTF-8"};
    std::string m_layout = "us";
    std::string m_variant;
    std::atomic<bool> m_interactive = false;
    std::atomic<bool> m_localedWrite = false;
    bool m_ready = false;
};

class LocaleTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!Connection::session(&m_loop))
            GTEST_SKIP() << "No session bus; run the tests in dbus-run-session";
        m_service = std::make_unique<FakeLocaleServices>();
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
    std::unique_ptr<FakeLocaleServices> m_service;
};

} // namespace

TEST_F(LocaleTest, ReadsLocaleAndKeyboardAtOnce)
{
    locale::Locale localed(Connection::session(&m_loop));
    ASSERT_TRUE(localed.isAvailable());
    EXPECT_EQ(localed.localeVariable("LANG"), "en_SG.UTF-8");
    EXPECT_TRUE(localed.localeVariable("LC_TIME").empty());
    EXPECT_EQ(localed.keyboardLayout(), "us");
}

TEST_F(LocaleTest, SetsTheLanguageAsLang)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setLanguage("de_DE.UTF-8", [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "");
    EXPECT_EQ(localed.localeVariable("LANG"), "de_DE.UTF-8");
    EXPECT_EQ(m_service->lastLocale(), (std::vector<std::string>{"LANG=de_DE.UTF-8"}));
    EXPECT_TRUE(m_service->askedInteractively());
    EXPECT_FALSE(m_service->localedWasAskedToWrite());
}

TEST_F(LocaleTest, SetsTheKeyboardLayout)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setKeyboardLayout("de", "nodeadkeys", [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "");
    EXPECT_EQ(localed.keyboardLayout(), "de");
    EXPECT_EQ(localed.keyboardVariant(), "nodeadkeys");
    EXPECT_EQ(m_service->lastLayout(), "de");
    EXPECT_EQ(m_service->lastVariant(), "nodeadkeys");
    EXPECT_TRUE(m_service->askedInteractively());
    EXPECT_FALSE(m_service->localedWasAskedToWrite());
}

// The compositor follows the layout the Setup Assistant sets from another
// process (Requirement 14.8).
TEST_F(LocaleTest, ReadsAChangeAnotherProcessMadeAgain)
{
    locale::Locale localed(Connection::session(&m_loop));
    int changes = 0;
    base::Subscription subscription = localed.changed.connect([&] { ++changes; });
    m_service->changeKeyboardElsewhere("fr");
    ASSERT_TRUE(waitFor([&] { return localed.keyboardLayout() == "fr"; }));
    EXPECT_GE(changes, 1);
}

TEST_F(LocaleTest, ReportsTheServiceError)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setKeyboardLayout("zz", {}, [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "Not a keyboard layout of this system: zz");
    EXPECT_EQ(localed.keyboardLayout(), "us");
}

TEST_F(LocaleTest, RejectsMalformedInputWithoutReachingTheService)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setLanguage("", [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());
    EXPECT_NE(error, "unset");

    error = "unset";
    localed.setLocale({"en_US.UTF-8"}, [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());

    error = "unset";
    localed.setKeyboardLayout("", {}, [&](const std::string& message) { error = message; });
    EXPECT_FALSE(error.empty());
    EXPECT_FALSE(m_service->askedInteractively());
}
