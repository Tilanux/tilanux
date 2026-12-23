// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.

#include "InstallationClient.h"
#include "PowerInhibition.h"

#include "base/DBus.h"
#include "base/EventLoop.h"

#include <gtest/gtest.h>

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace tilanux;

// logind's Inhibit on a session bus connection of its own: it hands out the
// write end of a pipe, and the read end tells whether anyone still holds it.
class FakeLogind
{
public:
    explicit FakeLogind(base::EventLoop* loop)
        : m_bus(base::dbus::Connection::open(base::dbus::Connection::Bus::Session, loop))
    {
        if (!m_bus)
            return;
        m_object = std::make_unique<base::dbus::Object>(m_bus.get(), "/org/freedesktop/login1",
                                                        "org.freedesktop.login1.Manager");
        m_object->addMethod("Inhibit", [this](const std::string& what, const std::string& who,
                                              const std::string& why, const std::string& mode) {
            lastInhibit = {what, who, why, mode};
            int ends[2];
            if (pipe2(ends, O_CLOEXEC) != 0)
                return base::dbus::UnixFd();
            readEnds.push_back(ends[0]);
            return base::dbus::UnixFd::adopt(ends[1]);
        });
        m_valid = m_object->publish() && m_bus->requestName("org.freedesktop.login1");
    }

    ~FakeLogind()
    {
        if (m_bus)
            m_bus->releaseName("org.freedesktop.login1");
        for (int fd : readEnds)
            close(fd);
    }

    bool hasBus() const { return m_bus != nullptr; }
    bool isValid() const { return m_valid; }

    // Whether the descriptor handed out last is still open anywhere.
    bool held() const
    {
        if (readEnds.empty())
            return false;
        pollfd descriptor {readEnds.back(), POLLIN, 0};
        return poll(&descriptor, 1, 0) == 0;
    }

    std::vector<std::string> lastInhibit;
    std::vector<int> readEnds;

private:
    std::unique_ptr<base::dbus::Connection> m_bus;
    std::unique_ptr<base::dbus::Object> m_object;
    bool m_valid = false;
};

static bool runUntil(base::EventLoop& loop, const std::function<bool()>& done)
{
    if (done())
        return true;
    const int check = loop.startTimer(std::chrono::milliseconds(5), true, [&] {
        if (done())
            loop.quit();
    });
    const int timeout = loop.startTimer(std::chrono::seconds(5), false, [&] { loop.quit(); });
    loop.run();
    loop.stopTimer(check);
    loop.stopTimer(timeout);
    return done();
}

// One test: the fake takes logind's name, which tests run side by side on the
// same bus could not share.
TEST(PowerInhibition, holdsSleepIdleAndTheLidUntilReleased)
{
    base::EventLoop loop;
    FakeLogind logind(&loop);
    if (!logind.hasBus())
        GTEST_SKIP() << "No session bus";
    ASSERT_TRUE(logind.isValid());
    std::unique_ptr<base::dbus::Connection> bus =
            base::dbus::Connection::open(base::dbus::Connection::Bus::Session, &loop);
    ASSERT_TRUE(bus);
    PowerInhibition keepAwake(bus.get());

    keepAwake.hold();
    ASSERT_TRUE(runUntil(loop, [&] { return keepAwake.isHeld(); }));
    EXPECT_EQ(logind.lastInhibit, (std::vector<std::string> {"sleep:idle:handle-lid-switch", "Tilanux Installer",
                                                             "Installing the system", "block"}));
    EXPECT_TRUE(logind.held());
    keepAwake.hold();
    EXPECT_EQ(logind.readEnds.size(), 1u);

    keepAwake.release();
    EXPECT_FALSE(keepAwake.isHeld());
    EXPECT_TRUE(runUntil(loop, [&] { return !logind.held(); }));

    // Released before logind answered: the inhibitor it hands out is dropped.
    keepAwake.hold();
    keepAwake.release();
    ASSERT_TRUE(runUntil(loop, [&] { return logind.readEnds.size() == 2 && !logind.held(); }));
    EXPECT_FALSE(keepAwake.isHeld());
}

TEST(InstallationClient, reconcilesWithoutReplaying)
{
    namespace dbus = base::dbus;
    base::EventLoop loop;
    auto service = dbus::Connection::open(dbus::Connection::Bus::Session, &loop);
    auto client = dbus::Connection::open(dbus::Connection::Bus::Session, &loop);
    ASSERT_TRUE(service && client);
    dbus::Object job(service.get(), installer::kPath, installer::kInterface);
    int submissions = 0;
    int queries = 0;
    int inhibitors = 0;
    std::string phase = "idle";
    std::string stage;
    const std::string disk = "/dev/test";
    double progress = 0;
    std::optional<dbus::MethodCall> pending;
    job.addMethod("GetState", [&] {
        ++queries;
        return std::make_tuple(phase, disk, stage, progress, std::string("Authorization denied"));
    });
    job.addMethod("Install", "a{sv}", "", [&](dbus::MethodCall& call) {
        ++submissions;
        pending = call;
        phase = "authorizing";
        job.emitPropertiesChanged({"Running"});
    });
    job.addProperty("Running", [&] { return phase == "authorizing" || phase == "running"; });
    job.addSignal("Progress", "sd");
    job.addSignal("Finished", "bs");
    dbus::Object saver(service.get(), "/ScreenSaver", "org.freedesktop.ScreenSaver");
    saver.addMethod("Inhibit", [&](std::string, std::string) {
        ++inhibitors;
        return uint32_t(42);
    });
    saver.addMethod("UnInhibit", [&](uint32_t cookie) {
        EXPECT_EQ(cookie, 42u);
        --inhibitors;
    });
    ASSERT_TRUE(job.publish() && saver.publish());
    ASSERT_TRUE(service->requestName(installer::kService));
    ASSERT_TRUE(service->requestName("org.freedesktop.ScreenSaver"));
    installer::Options options;
    options.disk = disk;
    int failures = 0;
    int successes = 0;
    const auto finished = [&](bool success, const std::string& error) {
        EXPECT_EQ(success, error.empty());
        success ? ++successes : ++failures;
    };
    {
        InstallationClient backend(client.get(), client.get());
        backend.onFinished = finished;
        ASSERT_TRUE(runUntil(loop, [&] { return queries > 0; }));
        backend.install(options);
        backend.install(options);
        EXPECT_TRUE(backend.isRunning());
        ASSERT_TRUE(runUntil(loop, [&] { return pending && inhibitors == 1; }));
        EXPECT_EQ(submissions, 1);
        phase = "failed";
        pending->replyError("org.freedesktop.DBus.Error.AccessDenied", "Authorization denied");
        pending.reset();
        job.emitPropertiesChanged({"Running"});
        ASSERT_TRUE(runUntil(loop, [&] { return failures == 1 && inhibitors == 0; }));
        EXPECT_FALSE(backend.isRunning());
        backend.install(options);
        ASSERT_TRUE(runUntil(loop, [&] { return pending && inhibitors == 1; }));
        phase = "running";
        stage = installer::kStageCopy;
        progress = 0.48;
        pending->reply();
        pending.reset();
    }
    ASSERT_TRUE(runUntil(loop, [&] { return inhibitors == 0; }));
    InstallationClient reopened(client.get(), client.get());
    reopened.onFinished = finished;
    double seen = 0;
    reopened.onProgress = [&](const std::string&, double value) { seen = value; };
    ASSERT_TRUE(runUntil(loop, [&] { return seen == 0.48 && inhibitors == 1; }));
    EXPECT_EQ(reopened.destination(), disk);
    reopened.install(options);
    job.emitSignal("Progress", std::string(installer::kStageFinish), 1.0);
    ASSERT_TRUE(runUntil(loop, [&] { return seen == 1; }));
    EXPECT_TRUE(reopened.isRunning());
    EXPECT_EQ(successes, 0);
    service->releaseName(installer::kService);
    ASSERT_TRUE(runUntil(loop, [&] { return reopened.uncertain(); }));
    EXPECT_TRUE(reopened.isRunning());
    EXPECT_EQ(failures, 1);
    reopened.install(options);
    ASSERT_TRUE(service->requestName(installer::kService));
    ASSERT_TRUE(runUntil(loop, [&] { return !reopened.uncertain() && seen == 0.48; }));
    phase = "succeeded";
    job.emitSignal("Finished", true, std::string());
    ASSERT_TRUE(runUntil(loop, [&] { return successes == 1 && inhibitors == 0; }));
    EXPECT_FALSE(reopened.isRunning());
    EXPECT_EQ(submissions, 2);
    EXPECT_EQ(failures, 1);
}
