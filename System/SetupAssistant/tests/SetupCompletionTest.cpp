// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Completing setup: it is requested only once every required step reported
// success, and the assistant's end of the Setup shell's handoff channel
// sends one request, carrying the account name and password, and hears the
// shell's reply or the channel closing.

#include "SessionHandoffClient.h"
#include "SetupCompletion.h"
#include "SetupProgress.h"
#include "SetupWorkflow.h"
#include "base/EventLoop.h"
#include "base/SetupHandoff.h"

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <fcntl.h>
#include <optional>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

using namespace tilanux;
using namespace tilanux::setup;
namespace handoff = tilanux::base::setup_handoff;

namespace {

SetupProgress everyStep(bool withNetwork)
{
    SetupProgress progress;
    for (SetupStep step : kSetupStepOrder) {
        if (step != SetupStep::Final && (withNetwork || step != SetupStep::Network))
            progress.complete(step);
    }
    progress.account = RecordedAccount {"ada", 1000, {}};
    return progress;
}

// Runs `loop` until a callback quits it with 0, or a deadline with 1; true
// only for the callback that set `done`.
bool runUntil(base::EventLoop& loop, const bool& done)
{
    const int deadline = loop.startTimer(std::chrono::seconds(5), false, [&loop] { loop.quit(1); });
    const int code = loop.run();
    loop.stopTimer(deadline);
    return code == 0 && done;
}

struct Channel
{
    Channel() { EXPECT_TRUE(handoff::createChannel(ends)); }
    ~Channel()
    {
        if (ends[0] >= 0)
            ::close(ends[0]);
    }
    int ends[2] {-1, -1};
};

} // namespace

TEST(SetupCompletion, WaitsForEveryRequiredStep)
{
    const SetupWorkflow withDevice(NetworkDevices::Present);
    EXPECT_EQ(stepBlockingCompletion(SetupProgress {}, withDevice), SetupStep::Language);

    SetupProgress progress = everyStep(true);
    EXPECT_EQ(stepBlockingCompletion(progress, withDevice), std::nullopt);

    progress.forget(SetupStep::DateTime);
    EXPECT_EQ(stepBlockingCompletion(progress, withDevice), SetupStep::DateTime);
}

TEST(SetupCompletion, OmitsTheNetworkStepWithoutADevice)
{
    const SetupProgress progress = everyStep(false);
    EXPECT_EQ(stepBlockingCompletion(progress, SetupWorkflow(NetworkDevices::Absent)), std::nullopt);
    EXPECT_EQ(stepBlockingCompletion(progress, SetupWorkflow(NetworkDevices::Present)), SetupStep::Network);
}

TEST(SetupCompletion, NeedsTheAccountsUid)
{
    const SetupWorkflow workflow(NetworkDevices::Present);
    SetupProgress progress = everyStep(true);
    progress.account->uid.reset();
    progress.account->listedBefore = {1000};
    EXPECT_EQ(stepBlockingCompletion(progress, workflow), SetupStep::Account);
    progress.account.reset();
    EXPECT_EQ(stepBlockingCompletion(progress, workflow), SetupStep::Account);
}

TEST(SessionHandoffClient, AdoptsOnlyASequencedPacketSocket)
{
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor(""), std::nullopt);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor("three"), std::nullopt);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor("2"), std::nullopt);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor("-1"), std::nullopt);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor("3 "), std::nullopt);

    int pipe[2];
    ASSERT_EQ(::pipe(pipe), 0);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor(std::to_string(pipe[0])), std::nullopt);
    ::close(pipe[0]);
    ::close(pipe[1]);

    int stream[2];
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_STREAM, 0, stream), 0);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor(std::to_string(stream[0])), std::nullopt);
    ::close(stream[0]);
    ::close(stream[1]);

    // As the assistant inherits it: without close-on-exec, which adopting sets.
    int packet[2];
    ASSERT_EQ(::socketpair(AF_UNIX, SOCK_SEQPACKET, 0, packet), 0);
    EXPECT_EQ(SessionHandoffClient::adoptDescriptor(std::to_string(packet[1])), packet[1]);
    EXPECT_TRUE(::fcntl(packet[1], F_GETFD) & FD_CLOEXEC);
    ::close(packet[0]);
    ::close(packet[1]);
}

TEST(SessionHandoffClient, SendsOneRequestAndHearsTheReply)
{
    base::EventLoop loop;
    Channel channel;
    SessionHandoffClient client(loop, channel.ends[1]);
    ASSERT_TRUE(client.isAvailable());

    bool done = false;
    bool started = false;
    std::string description;
    ASSERT_TRUE(client.request("ada", "correct horse", [&](bool sessionStarted, const std::string& text) {
        done = true;
        loop.quit(0);
        started = sessionStarted;
        description = text;
    }));
    // One request, ever.
    EXPECT_FALSE(client.isAvailable());
    EXPECT_FALSE(client.request("ada", "again", [](bool, const std::string&) {}));

    std::array<char, handoff::kMaximumRequestSize + 1> message {};
    const ssize_t size = ::recv(channel.ends[0], message.data(), message.size(), 0);
    ASSERT_GT(size, 0);
    const std::optional<handoff::Request> request =
            handoff::parseRequest(std::string_view(message.data(), size_t(size)));
    ASSERT_TRUE(request);
    EXPECT_EQ(request->userName, "ada");
    EXPECT_EQ(request->password, "correct horse");

    ASSERT_TRUE(handoff::sendReply(channel.ends[0], handoff::ReplyStatus::SessionStarted, "started"));
    ASSERT_TRUE(runUntil(loop, done));
    EXPECT_TRUE(started);
    EXPECT_EQ(description, "started");
}

TEST(SessionHandoffClient, ReportsAFailureTheShellReplies)
{
    base::EventLoop loop;
    Channel channel;
    SessionHandoffClient client(loop, channel.ends[1]);
    bool done = false;
    bool started = true;
    std::string description;
    ASSERT_TRUE(client.request("ada", "secret", [&](bool sessionStarted, const std::string& text) {
        done = true;
        loop.quit(0);
        started = sessionStarted;
        description = text;
    }));
    ASSERT_TRUE(handoff::sendReply(channel.ends[0], handoff::ReplyStatus::Failed, "Sign-in failed"));
    ASSERT_TRUE(runUntil(loop, done));
    EXPECT_FALSE(started);
    EXPECT_EQ(description, "Sign-in failed");
}

TEST(SessionHandoffClient, ReportsAChannelClosedBeforeAReply)
{
    base::EventLoop loop;
    Channel channel;
    SessionHandoffClient client(loop, channel.ends[1]);
    bool done = false;
    bool started = true;
    ASSERT_TRUE(client.request("ada", "secret", [&](bool sessionStarted, const std::string&) {
        done = true;
        loop.quit(0);
        started = sessionStarted;
    }));
    ::close(std::exchange(channel.ends[0], -1));
    ASSERT_TRUE(runUntil(loop, done));
    EXPECT_FALSE(started);
}

TEST(SessionHandoffClient, IsUnavailableWithoutAChannel)
{
    base::EventLoop loop;
    SessionHandoffClient client(loop, -1);
    EXPECT_FALSE(client.isAvailable());
    EXPECT_FALSE(client.request("ada", "secret", [](bool, const std::string&) {}));
}
