// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SETUP_SETUP_ASSISTANT_PROCESS_H_
#define TILANUX_SHELL_SETUP_SETUP_ASSISTANT_PROCESS_H_

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "Shells/Hosting/ProcessIdentity.h"
#include "auth/Secret.h"
#include "base/Process.h"
#include "base/Signal.h"
#include "base/Timer.h"

namespace tilanux::shell {

class AssistantHandoffChannel;

// The Setup Assistant, which the Setup shell starts itself, and the handoff
// channel to it (Requirement 16.8). Each start makes a fresh channel and
// gives the assistant its end as the program's only inherited descriptor,
// named by --handoff-fd; the process started is pinned by PID, start time
// and executable, and a handoff request is accepted only over that channel
// and only from that process. No bus name, socket path or environment
// variable leads to the channel.
//
// An assistant that exits before it asked for the handoff is started
// again, with a fresh channel, at most five times in a row within its first
// thirty seconds of running, a second later each time and two more for each
// restart before. The new process holds no password: the handoff asks for it
// again.
class SetupAssistantProcess
{
public:
    static constexpr char kExecutable[] = "/usr/bin/tilanux-setup-assistant";

    explicit SetupAssistantProcess(std::string executable = kExecutable);
    SetupAssistantProcess(const SetupAssistantProcess &) = delete;
    SetupAssistantProcess &operator=(const SetupAssistantProcess &) = delete;
    // Ends the assistant, if it runs.
    ~SetupAssistantProcess();

    // Starts the assistant unless it runs or the handoff was requested.
    void start();
    // The assistant asked for the handoff. Whatever its outcome, setup is
    // over in this session: the display manager puts the account's session
    // or the login screen in its place, and an assistant that exits now is
    // not started again, so setup is never entered twice.
    void setHandoffRequested();

    // The assistant started and pinned; none while none runs.
    const std::optional<ProcessIdentity> &identity() const { return m_identity; }
    // The assistant started or exited.
    base::Signal<> changed;

    // Answers one handoff request of the assistant that made it; does nothing
    // once that assistant is gone.
    using Reply = std::function<void(bool sessionStarted, const std::string &description)>;
    // A handoff request of the assistant the shell started, verified.
    std::function<void(const std::string &userName, auth::Secret password, Reply reply)> onHandoffRequested;

private:
    void exited(int code, bool crashed);
    void restartLater();

    const std::string m_executable;
    base::Process m_process;
    std::unique_ptr<AssistantHandoffChannel> m_channel;
    std::optional<ProcessIdentity> m_identity;
    base::Timer m_restart;
    std::chrono::steady_clock::time_point m_startedAt;
    int m_restarts = 0;
    bool m_handoffRequested = false;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SETUP_SETUP_ASSISTANT_PROCESS_H_
