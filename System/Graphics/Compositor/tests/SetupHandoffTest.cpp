// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The Setup shell's Session_Handoff (Requirements 16.5, 16.7, 16.8): the
// shell accepts a handoff request only from the Setup Assistant process it
// started; the created account's password, carried from the assistant to
// the display manager's greeter protocol, authenticates the account and
// starts its session, and a wrong one fails the handoff; no buffer of the
// shell's holds the password once it is released.
//
// The assistant is a stand-in program (setup/AssistantStandIn.cpp) that the
// shell's SetupAssistantProcess starts as it starts the real one, and the
// display manager is a fake greeter (setup/FakeGreeter.cpp) in a process of
// its own. Neither ever holds the password in this process, so any copy of
// it found here is the shell's.
//
// This program replaces operator new and delete: every block this process
// frees while a password is watched is searched for it before it is freed.
// A copy left on the stack or in memory never freed is outside that search.

#include "Shells/Hosting/ProcessIdentity.h"
#include "Shells/Setup/AssistantHandoffChannel.h"
#include "Shells/Setup/SessionHandoff.h"
#include "Shells/Setup/SetupAssistantProcess.h"
#include "auth/Secret.h"
#include "base/Process.h"
#include "base/SetupHandoff.h"
#include "LoopTestUtil.h"
#include "ProcessTestUtil.h"
#include "TemporaryDirectory.h"

#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <malloc.h>
#include <new>
#include <optional>
#include <string>
#include <string.h>
#include <string_view>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

#include <gtest/gtest.h>

using namespace tilanux;
namespace handoff = tilanux::base::setup_handoff;

namespace {

constexpr char kUser[] = "ada";
// Longer than any string keeps inline, so every copy is a heap block.
constexpr char kPassword[] = "handoff-test-correct-horse-battery";
constexpr char kWrongPassword[] = "handoff-test-wrong-staple-password";

// The password searched for in freed blocks, and how many held it.
std::atomic<const char *> g_watched {nullptr};
std::atomic<int> g_unwipedFrees {0};

void inspect(void *pointer)
{
    const char *watched = g_watched.load(std::memory_order_relaxed);
    if (!pointer || !watched)
        return;
    if (::memmem(pointer, ::malloc_usable_size(pointer), watched, std::strlen(watched)))
        g_unwipedFrees.fetch_add(1, std::memory_order_relaxed);
}

// Watches `password` in this process's freed blocks while it lives.
class FreedPasswordWatch
{
public:
    explicit FreedPasswordWatch(const char *password)
    {
        g_unwipedFrees = 0;
        g_watched = password;
    }
    ~FreedPasswordWatch() { g_watched = nullptr; }
    int unwipedFrees() const { return g_unwipedFrees.load(); }
};

void *allocate(std::size_t size)
{
    if (void *pointer = std::malloc(size ? size : 1))
        return pointer;
    throw std::bad_alloc();
}

} // namespace

// malloc-based, so a freed block's size is malloc_usable_size()'s.
void *operator new(std::size_t size)
{
    return allocate(size);
}

void *operator new[](std::size_t size)
{
    return allocate(size);
}

void operator delete(void *pointer) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

void operator delete(void *pointer, std::size_t) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

void operator delete[](void *pointer) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

void operator delete[](void *pointer, std::size_t) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

namespace {

std::string selfExecutable()
{
    std::error_code error;
    return std::filesystem::read_symlink("/proc/self/exe", error).string();
}

// Written with system calls from the constant, so no buffer of this process
// holds a copy.
bool writeFile(const std::string &path, const char *data)
{
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    const size_t size = std::strlen(data);
    const bool written = ::write(fd, data, size) == ssize_t(size);
    return ::close(fd) == 0 && written;
}

std::optional<handoff::Reply> receiveReply(int fd)
{
    std::optional<handoff::Reply> reply;
    test::runUntil([&] {
        char message[handoff::kMaximumReplySize + 1];
        const ssize_t received = ::recv(fd, message, sizeof(message), MSG_DONTWAIT);
        if (received <= 0)
            return false;
        reply = handoff::parseReply(std::string_view(message, size_t(received)));
        return true;
    });
    return reply;
}

// A request as sendRequest() builds it, for a process that cannot allocate
// after fork() to send.
std::string requestMessage(std::string_view user, std::string_view password)
{
    std::string message(1, handoff::kRequest);
    const uint32_t length = uint32_t(user.size());
    message.append(reinterpret_cast<const char *>(&length), sizeof(length));
    message += user;
    message += password;
    return message;
}

// A request sent on `fd` by a child of this process: the same executable
// and user, another PID. True when the child sent it whole.
bool sendFromChild(int fd, const std::string &message)
{
    const pid_t child = ::fork();
    if (child < 0)
        return false;
    if (child == 0) {
        const ssize_t sent = ::send(fd, message.data(), message.size(), MSG_NOSIGNAL);
        ::_exit(sent == ssize_t(message.size()) ? 0 : 1);
    }
    int status = 0;
    while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// The handoff of the Setup composition (SetupComposition::handOff) without
// its window hosting: the assistant the shell started, verified, asks; the
// shell hands the account over through the greeter protocol and answers.
struct HandoffOutcome {
    std::optional<std::string> requestedUser;
    std::optional<bool> sessionStarted;
    std::optional<int> greeterStatus;
    std::optional<handoff::Reply> assistantReply;
};

HandoffOutcome runHandoff(const test::TemporaryDirectory &directory, const char *sentPassword)
{
    HandoffOutcome outcome;
    EXPECT_TRUE(writeFile(directory.filePath("user"), kUser));
    EXPECT_TRUE(writeFile(directory.filePath("password"), sentPassword));
    EXPECT_TRUE(writeFile(directory.filePath("account-password"), kPassword));

    // The display manager's greeter socket, listening before anything
    // connects, held by the fake greeter alone once it runs.
    const std::string socketPath = directory.filePath("greeter");
    const int listening = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    sockaddr_un address {};
    address.sun_family = AF_UNIX;
    std::strncpy(address.sun_path, socketPath.c_str(), sizeof(address.sun_path) - 1);
    EXPECT_GE(listening, 0);
    EXPECT_EQ(::bind(listening, reinterpret_cast<const sockaddr *>(&address), sizeof(address)), 0);
    EXPECT_EQ(::listen(listening, 1), 0);
    base::Process greeter(core::mainLoop());
    greeter.onFinished = [&](int code, bool crashed) { outcome.greeterStatus = crashed ? -code : code; };
    greeter.setInheritedFd(listening);
    EXPECT_TRUE(greeter.start(TILANUX_TEST_FAKE_GREETER, {kUser, directory.filePath("account-password")}));
    greeter.setInheritedFd(-1);
    ::close(listening);

    const test::ScopedEnvironmentVariable handoffDirectory("TILANUX_TEST_HANDOFF_DIRECTORY", directory.path());
    {
        shell::SetupAssistantProcess assistant(TILANUX_TEST_ASSISTANT_STAND_IN);
        shell::SessionHandoff sessionHandoff(socketPath);
        assistant.onHandoffRequested = [&](const std::string &userName, auth::Secret password,
                                           shell::SetupAssistantProcess::Reply reply) {
            outcome.requestedUser = userName;
            assistant.setHandoffRequested();
            sessionHandoff.handOff(userName, std::move(password),
                                   [&outcome, reply = std::move(reply)](bool started, const std::string &description) {
                                       outcome.sessionStarted = started;
                                       reply(started, description);
                                   });
        };
        assistant.start();
        EXPECT_TRUE(assistant.identity());
        // The stand-in exits once it heard the reply.
        EXPECT_TRUE(test::runUntil(
                [&] { return outcome.sessionStarted && outcome.greeterStatus && !assistant.identity(); },
                std::chrono::seconds(20)));
        // A handoff is requested once; the assistant is not started again.
        EXPECT_TRUE(sessionHandoff.wasRequested());
        assistant.start();
        EXPECT_FALSE(assistant.identity());
    }
    char reply[handoff::kMaximumReplySize + 1];
    const int fd = ::open(directory.filePath("reply").c_str(), O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        const ssize_t length = ::read(fd, reply, sizeof(reply));
        ::close(fd);
        if (length > 0)
            outcome.assistantReply = handoff::parseReply(std::string_view(reply, size_t(length)));
    }
    return outcome;
}

} // namespace

TEST(SetupHandoff, AcceptsARequestOnlyFromTheAssistantItStarted)
{
    const FreedPasswordWatch watch(kPassword);
    int ends[2];
    ASSERT_TRUE(handoff::createChannel(ends));
    ASSERT_TRUE(shell::AssistantHandoffChannel::receiveCredentials(ends[0]));
    // This process stands in for the assistant the shell started.
    const std::string executable = selfExecutable();
    const std::optional<shell::ProcessIdentity> assistant = shell::ProcessIdentity::pin(::getpid(), executable.c_str());
    ASSERT_TRUE(assistant);
    shell::AssistantHandoffChannel channel(ends[0], *assistant, executable);
    int requests = 0;
    std::string requestedUser;
    bool passwordReceived = false;
    channel.onRequest = [&](const std::string &userName, auth::Secret password) {
        ++requests;
        requestedUser = userName;
        passwordReceived = std::string_view(password.constData(), password.size()) == kPassword;
    };

    // Another process, though it runs the same executable as the same user
    // and holds the assistant's end, is refused, and nothing is handed over.
    ASSERT_TRUE(sendFromChild(ends[1], requestMessage(kUser, "a-password-from-another-process")));
    std::optional<handoff::Reply> reply = receiveReply(ends[1]);
    ASSERT_TRUE(reply);
    EXPECT_EQ(reply->status, handoff::ReplyStatus::Failed);
    EXPECT_EQ(requests, 0);

    // The assistant itself is heard.
    ASSERT_TRUE(handoff::sendRequest(ends[1], kUser, kPassword));
    ASSERT_TRUE(test::runUntil([&] { return requests == 1; }));
    EXPECT_EQ(requestedUser, kUser);
    EXPECT_TRUE(passwordReceived);
    channel.reply(handoff::ReplyStatus::SessionStarted, "started");
    reply = receiveReply(ends[1]);
    ASSERT_TRUE(reply);
    EXPECT_EQ(reply->status, handoff::ReplyStatus::SessionStarted);
    EXPECT_EQ(reply->description, "started");
    ::close(ends[1]);
    EXPECT_EQ(watch.unwipedFrees(), 0);
}

TEST(SetupHandoff, RefusesAPidThatIsNoLongerTheAssistant)
{
    const std::string executable = selfExecutable();
    const std::optional<shell::ProcessIdentity> self = shell::ProcessIdentity::pin(::getpid(), executable.c_str());
    ASSERT_TRUE(self);
    // The assistant's PID with another start time: the PID now belongs to
    // another process. And the assistant's PID and start time, running
    // another executable than the assistant's.
    const shell::ProcessIdentity reused {self->pid, self->startTime + 1};
    const struct {
        shell::ProcessIdentity identity;
        std::string executable;
    } impostors[] = {{reused, executable}, {*self, "/bin/sh"}};
    for (const auto &impostor : impostors) {
        int ends[2];
        ASSERT_TRUE(handoff::createChannel(ends));
        ASSERT_TRUE(shell::AssistantHandoffChannel::receiveCredentials(ends[0]));
        shell::AssistantHandoffChannel channel(ends[0], impostor.identity, impostor.executable);
        int requests = 0;
        channel.onRequest = [&](const std::string &, auth::Secret) { ++requests; };
        ASSERT_TRUE(handoff::sendRequest(ends[1], kUser, kPassword));
        const std::optional<handoff::Reply> reply = receiveReply(ends[1]);
        ASSERT_TRUE(reply);
        EXPECT_EQ(reply->status, handoff::ReplyStatus::Failed);
        EXPECT_EQ(requests, 0);
        ::close(ends[1]);
    }
}

TEST(SetupHandoff, TheCreatedAccountsPasswordStartsItsSession)
{
    const test::TemporaryDirectory directory;
    HandoffOutcome outcome;
    int unwipedFrees = 0;
    {
        const FreedPasswordWatch watch(kPassword);
        outcome = runHandoff(directory, kPassword);
        unwipedFrees = watch.unwipedFrees();
    }
    ASSERT_TRUE(outcome.requestedUser);
    EXPECT_EQ(*outcome.requestedUser, kUser);
    // The fake greeter authenticated the account with its password and
    // started the display manager's default session.
    EXPECT_EQ(outcome.greeterStatus, 0);
    EXPECT_EQ(outcome.sessionStarted, true);
    ASSERT_TRUE(outcome.assistantReply);
    EXPECT_EQ(outcome.assistantReply->status, handoff::ReplyStatus::SessionStarted);
    // Every buffer of the shell that held the password was wiped before it
    // was freed: the channel's message, the secret, the greeter frames.
    EXPECT_EQ(unwipedFrees, 0);
}

TEST(SetupHandoff, AWrongPasswordFailsTheHandoff)
{
    const test::TemporaryDirectory directory;
    HandoffOutcome outcome;
    int unwipedFrees = 0;
    {
        const FreedPasswordWatch watch(kWrongPassword);
        outcome = runHandoff(directory, kWrongPassword);
        unwipedFrees = watch.unwipedFrees();
    }
    ASSERT_TRUE(outcome.requestedUser);
    // The fake greeter refused the password; the conversation was cancelled.
    EXPECT_EQ(outcome.greeterStatus, 1);
    EXPECT_EQ(outcome.sessionStarted, false);
    ASSERT_TRUE(outcome.assistantReply);
    EXPECT_EQ(outcome.assistantReply->status, handoff::ReplyStatus::Failed);
    EXPECT_EQ(unwipedFrees, 0);
}
