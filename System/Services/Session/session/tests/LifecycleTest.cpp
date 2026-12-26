// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

#include <gtest/gtest.h>

#include "CompositorProcess.h"
#include "TestUtil.h"

using tilanux::base::EventLoop;
using sessiontest::runUntil;

static std::string selfPath()
{
    char path[4096];
    const ssize_t length = ::readlink("/proc/self/exe", path, sizeof(path) - 1);
    return length > 0 ? std::string(path, size_t(length)) : std::string();
}

struct Counts
{
    int ready = 0;
    int failed = 0;
    int exited = 0;
};

static void track(CompositorProcess& process, Counts& counts)
{
    process.onReady = [&counts] { ++counts.ready; };
    process.onFailed = [&counts](const std::string&) { ++counts.failed; };
    process.onExited = [&counts](int) { ++counts.exited; };
}

TEST(SessionLifecycle, readyAndStop)
{
    EventLoop loop;
    setenv("SESSION_TEST_CHILD", "ready", 1);
    setenv("SESSION_TEST_ROLE", "desktop", 1);
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start(selfPath(), SessionRole::Desktop, "test-socket", "test-control");
    ASSERT_TRUE(runUntil(loop, [&] { return counts.ready == 1; }));
    EXPECT_TRUE(process.isReady());
    process.stop();
    EXPECT_FALSE(process.isReady());
    EXPECT_EQ(counts.failed, 0);
    EXPECT_EQ(counts.exited, 0);
}

TEST(SessionLifecycle, forwardsXwaylandReadinessPath)
{
    EventLoop loop;
    setenv("SESSION_TEST_CHILD", "xwayland", 1);
    setenv("SESSION_TEST_ROLE", "setup", 1);
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start(selfPath(), SessionRole::Setup, "test-socket", "test-control", 1000,
                  "/test-ready.json");
    ASSERT_TRUE(runUntil(loop, [&] { return counts.ready == 1; }));
    process.stop();
}

// The setup session's compositor alone is given the greeter socket, which
// the session manager keeps out of its own environment.
TEST(SessionLifecycle, givesTheGreeterSocketToTheCompositorAlone)
{
    EventLoop loop;
    unsetenv("GREETD_SOCK");
    setenv("SESSION_TEST_CHILD", "greeter", 1);
    setenv("SESSION_TEST_ROLE", "setup", 1);
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start(selfPath(), SessionRole::Setup, "test-socket", "test-control", 1000, {}, "/run/test-greeter.sock");
    ASSERT_TRUE(runUntil(loop, [&] { return counts.ready == 1; }));
    process.stop();
    EXPECT_EQ(std::getenv("GREETD_SOCK"), nullptr);
}

TEST(SessionLifecycle, startupFailure)
{
    EventLoop loop;
    setenv("SESSION_TEST_CHILD", "exit", 1);
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start(selfPath(), SessionRole::Desktop, "test-socket", "test-control");
    ASSERT_TRUE(runUntil(loop, [&] { return counts.failed == 1; }));
    EXPECT_FALSE(process.isReady());
}

TEST(SessionLifecycle, timeout)
{
    EventLoop loop;
    setenv("SESSION_TEST_CHILD", "hang", 1);
    setenv("SESSION_TEST_ROLE", "login", 1);
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start(selfPath(), SessionRole::Login, "test-socket", "test-control", 30);
    ASSERT_TRUE(runUntil(loop, [&] { return counts.failed == 1; }));
    EXPECT_FALSE(process.isReady());
}

TEST(SessionLifecycle, missingExecutable)
{
    EventLoop loop;
    CompositorProcess process;
    Counts counts;
    track(process, counts);
    process.start("/does-not-exist/tilanux-compositor", SessionRole::Desktop, "test-socket",
                  "test-control");
    EXPECT_EQ(counts.failed, 1);
}

// Runs as the compositor: checks its command line and confirms startup.
static int runChild(const std::string& mode, int argc, char** argv)
{
    if (mode == "exit")
        return 1;
    // --socket <name> --ready-fd <fd> --shell-control-socket <path>
    // [--xwayland-ready-file <path>] --role <role>
    const std::vector<std::string> arguments(argv, argv + argc);
    if (arguments.size() != (mode == "xwayland" ? 11u : 9u) || arguments.at(2) != "test-socket"
        || arguments.at(6) != "test-control")
        return 2;
    // The session's role reaches the compositor; it is never left to a default.
    const char* role = std::getenv("SESSION_TEST_ROLE");
    if (!role || arguments.at(arguments.size() - 2) != "--role" || arguments.back() != role)
        return 5;
    if (mode == "xwayland"
        && (arguments.at(7) != "--xwayland-ready-file" || arguments.at(8) != "/test-ready.json"))
        return 4;
    // The greeter socket only where the session gave it.
    const char* greeter = std::getenv("GREETD_SOCK");
    if (mode == "greeter" ? !greeter || std::string(greeter) != "/run/test-greeter.sock" : greeter != nullptr)
        return 6;
    if (mode == "ready" || mode == "xwayland" || mode == "greeter") {
        const int fd = std::atoi(arguments.at(4).c_str());
        if (write(fd, "R", 1) != 1)
            return 3;
        close(fd);
    }
    // Until the session ends it.
    for (;;)
        pause();
}

int main(int argc, char** argv)
{
    const char* mode = std::getenv("SESSION_TEST_CHILD");
    if (mode && *mode)
        return runChild(mode, argc, argv);
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
