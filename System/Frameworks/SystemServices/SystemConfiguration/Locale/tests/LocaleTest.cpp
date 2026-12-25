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
#include <thread>
#include <vector>

#include "base/EventLoop.h"
#include "tilanux/locale/Locale.h"

using namespace tilanux;
using namespace tilanux::base;
using namespace tilanux::base::dbus;
using namespace std::chrono_literals;

namespace {

// org.freedesktop.locale1 on the session bus, on a thread of its own.
class FakeLocaled
{
public:
    FakeLocaled()
    {
        std::promise<bool> ready;
        m_thread = std::thread([this, &ready] { run(ready); });
        m_ready = ready.get_future().get();
    }
    ~FakeLocaled()
    {
        m_handle.post([this] { m_loop->quit(); });
        m_thread.join();
    }

    bool isReady() const { return m_ready; }
    bool askedInteractively() const { return m_interactive; }
    std::vector<std::string> lastLocale() const { return m_locale; }
    std::string lastLayout() const { return m_layout; }
    std::string lastVariant() const { return m_variant; }
    bool lastConvert() const { return m_convert; }

private:
    void run(std::promise<bool>& ready)
    {
        EventLoop loop;
        m_loop = &loop;
        m_handle = loop.handle();
        std::unique_ptr<Connection> connection = Connection::open(Connection::Bus::Session, &loop);
        if (!connection || !connection->requestName("org.freedesktop.locale1")) {
            ready.set_value(false);
            return;
        }
        Object object(connection.get(), "/org/freedesktop/locale1", "org.freedesktop.locale1");
        object.addProperty("Locale", [this] { return m_locale; });
        object.addProperty("X11Layout", [this] { return m_layout; });
        object.addProperty("X11Variant", [this] { return m_variant; });
        object.addProperty("X11Model", [] { return std::string(); });
        object.addProperty("X11Options", [] { return std::string(); });
        object.addProperty("VConsoleKeymap", [this] { return m_keymap; });
        object.addMethod("SetLocale", "asb", "", [this, &object](MethodCall& call) {
            std::vector<std::string> locale;
            bool interactive = false;
            call.read(locale, interactive);
            m_interactive = call.message().allowsInteractiveAuthorization();
            m_locale = locale;
            object.emitPropertiesChanged({"Locale"});
            call.reply();
        });
        object.addMethod("SetX11Keyboard", "ssssbb", "", [this, &object](MethodCall& call) {
            std::string layout, model, variant, options;
            bool convert = false, interactive = false;
            call.read(layout, model, variant, options, convert, interactive);
            m_interactive = call.message().allowsInteractiveAuthorization();
            if (layout == "zz") {
                call.replyError("org.freedesktop.locale1.Error", "Unknown layout");
                return;
            }
            m_layout = layout;
            m_variant = variant;
            m_convert = convert;
            m_keymap = convert ? layout : m_keymap;
            call.reply();
            object.emitPropertiesChanged({"X11Layout", "X11Variant", "VConsoleKeymap"});
        });
        ready.set_value(object.publish());
        loop.run();
    }

    std::thread m_thread;
    EventLoop* m_loop = nullptr;
    LoopHandle m_handle;
    std::vector<std::string> m_locale{"LANG=en_SG.UTF-8"};
    std::string m_layout = "us";
    std::string m_variant;
    std::string m_keymap = "us";
    std::atomic<bool> m_interactive = false;
    std::atomic<bool> m_convert = false;
    bool m_ready = false;
};

class LocaleTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!Connection::session(&m_loop))
            GTEST_SKIP() << "No session bus; run the tests in dbus-run-session";
        m_service = std::make_unique<FakeLocaled>();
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
    std::unique_ptr<FakeLocaled> m_service;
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
}

TEST_F(LocaleTest, SetsTheKeyboardLayoutAndConvertsTheConsole)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setKeyboardLayout("de", "nodeadkeys", [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "");
    EXPECT_EQ(localed.keyboardLayout(), "de");
    EXPECT_EQ(m_service->lastLayout(), "de");
    EXPECT_EQ(m_service->lastVariant(), "nodeadkeys");
    EXPECT_TRUE(m_service->lastConvert());
}

TEST_F(LocaleTest, ReportsTheServiceError)
{
    locale::Locale localed(Connection::session(&m_loop));
    std::string error = "unset";
    localed.setKeyboardLayout("zz", {}, [&](const std::string& message) { error = message; });
    ASSERT_TRUE(waitFor([&] { return error != "unset"; }));
    EXPECT_EQ(error, "Unknown layout");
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
}
