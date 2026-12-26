// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Shells/Setup/SetupAssistantProcess.h"

#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <utility>

#include "Shells/Setup/AssistantHandoffChannel.h"
#include "base/Logging.h"
#include "base/SetupHandoff.h"
#include "runtime/MainLoop.h"

namespace tilanux::shell {

namespace handoff = base::setup_handoff;

namespace {

const base::LogCategory cfSetup("tilanux.shell.setup");

constexpr int kMaximumRestarts = 5;
constexpr std::chrono::seconds kStableUptime {30};
constexpr std::chrono::milliseconds kRestartDelay {1000};
constexpr std::chrono::milliseconds kRestartBackoff {2000};

} // namespace

SetupAssistantProcess::SetupAssistantProcess(std::string executable)
    : m_executable(std::move(executable))
    , m_process(core::mainLoop())
    , m_restart(core::mainLoop())
{
    m_process.setOutputForwarded(true);
    m_process.setOomProtectionDropped(true);
    m_process.onFinished = [this](int code, bool crashed) { exited(code, crashed); };
    m_restart.setSingleShot(true);
    m_restart.onTimeout = [this] { start(); };
}

SetupAssistantProcess::~SetupAssistantProcess()
{
    m_restart.stop();
    m_restart.onTimeout = {};
    // The process goes with this; nothing it reports reaches here.
    m_process.onFinished = {};
    onHandoffRequested = {};
    m_channel.reset();
}

void SetupAssistantProcess::start()
{
    if (m_handoffRequested || m_process.isRunning())
        return;
    m_restart.stop();
    int ends[2];
    if (!handoff::createChannel(ends)) {
        CF_CRITICAL(cfSetup) << "Cannot make the Setup Assistant's handoff channel:" << std::strerror(errno);
        restartLater();
        return;
    }
    // Before the assistant runs, so none of its messages lacks credentials.
    if (!AssistantHandoffChannel::receiveCredentials(ends[0])) {
        CF_CRITICAL(cfSetup) << "Cannot verify the Setup Assistant's handoff channel:" << std::strerror(errno);
        ::close(ends[0]);
        ::close(ends[1]);
        restartLater();
        return;
    }
    // The assistant's end is its only inherited descriptor; the shell's end
    // is close-on-exec, and the assistant's own is closed here once given.
    m_process.setInheritedFd(ends[1]);
    const bool started = m_process.start(
            m_executable, {std::string("--") + handoff::kHandoffFdOption, std::to_string(base::Process::kInheritedFd)});
    ::close(ends[1]);
    m_process.setInheritedFd(-1);
    if (!started) {
        ::close(ends[0]);
        CF_CRITICAL(cfSetup) << "Cannot start" << m_executable;
        restartLater();
        return;
    }
    m_startedAt = std::chrono::steady_clock::now();
    // The start returns once the child runs the program: the executable is
    // the assistant's now, or the child is not the assistant.
    m_identity = ProcessIdentity::pin(m_process.pid(), m_executable.c_str());
    if (!m_identity) {
        ::close(ends[0]);
        CF_CRITICAL(cfSetup) << "The process started is not" << m_executable << "; ending it";
        m_process.kill();
        return;
    }
    m_channel = std::make_unique<AssistantHandoffChannel>(ends[0], *m_identity, m_executable);
    AssistantHandoffChannel *channel = m_channel.get();
    channel->onRequest = [this, channel](const std::string &userName, auth::Secret password) {
        Reply reply = [weak = channel->weakPtr()](bool sessionStarted, const std::string &description) {
            if (weak)
                weak->reply(sessionStarted ? handoff::ReplyStatus::SessionStarted : handoff::ReplyStatus::Failed,
                            description);
        };
        if (onHandoffRequested)
            onHandoffRequested(userName, std::move(password), std::move(reply));
        else
            reply(false, "The setup session cannot hand the login over.");
    };
    changed();
}

void SetupAssistantProcess::setHandoffRequested()
{
    m_handoffRequested = true;
    m_restart.stop();
}

void SetupAssistantProcess::exited(int code, bool crashed)
{
    m_channel.reset();
    m_identity.reset();
    changed();
    if (m_handoffRequested)
        return;
    if (std::chrono::steady_clock::now() - m_startedAt >= kStableUptime)
        m_restarts = 0;
    CF_WARNING(cfSetup) << "The Setup Assistant exited" << code << (crashed ? "(crashed)" : "(normally)");
    restartLater();
}

void SetupAssistantProcess::restartLater()
{
    if (m_handoffRequested || m_restart.isActive())
        return;
    if (m_restarts >= kMaximumRestarts) {
        CF_CRITICAL(cfSetup) << "The Setup Assistant failed" << m_restarts << "times; not starting it again";
        return;
    }
    const std::chrono::milliseconds delay = kRestartDelay + m_restarts * kRestartBackoff;
    ++m_restarts;
    m_restart.start(delay);
}

} // namespace tilanux::shell
