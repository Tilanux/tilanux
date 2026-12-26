// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SETUP_ASSISTANT_HANDOFF_CHANNEL_H_
#define TILANUX_SHELL_SETUP_ASSISTANT_HANDOFF_CHANNEL_H_

#include <array>
#include <functional>
#include <string>

#include "Shells/Hosting/ProcessIdentity.h"
#include "auth/Secret.h"
#include "base/SetupHandoff.h"
#include "base/WeakPtr.h"

struct ucred;

namespace tilanux::base {
class EventLoop;
}

namespace tilanux::shell {

// The Setup shell's end of the handoff channel of one Setup Assistant process
// (base/SetupHandoff.h). Only the shell and the process it started hold an
// end of the channel. A request is also accepted only when the kernel reports
// that this process sent it: SO_PASSCRED credentials naming the assistant's
// PID and this process's user, the PID still running the assistant's
// executable with the start time pinned when the shell started it. Anything
// else is refused, its bytes wiped. One request is answered at a time.
class AssistantHandoffChannel
{
public:
    // Asks the kernel to attach the sender's credentials to every message on
    // `fd`, the shell's end. Done before the assistant is started, so no
    // message it sends lacks them.
    static bool receiveCredentials(int fd);

    // Takes `fd`, the shell's end of the channel of `assistant`, which runs
    // `executable`.
    AssistantHandoffChannel(int fd, ProcessIdentity assistant, std::string executable);
    AssistantHandoffChannel(const AssistantHandoffChannel &) = delete;
    AssistantHandoffChannel &operator=(const AssistantHandoffChannel &) = delete;
    ~AssistantHandoffChannel();

    // A verified, well-formed request. The channel's buffer is wiped before
    // this runs: `password` is the only copy of the password in the shell.
    // Answer it with reply().
    std::function<void(const std::string &userName, auth::Secret password)> onRequest;

    // Answers the request in flight; does nothing without one.
    void reply(base::setup_handoff::ReplyStatus status, const std::string &description);

    bool isOpen() const { return m_fd >= 0; }
    base::WeakPtr<AssistantHandoffChannel> weakPtr() { return m_weak.getWeakPtr(); }

private:
    void readRequests();
    // False once the channel is closed or nothing is left to read.
    bool receive();
    bool isFromAssistant(const ucred &credentials) const;
    void refuse(const char *reason);
    void close();

    base::EventLoop &m_loop;
    int m_fd = -1;
    int m_watch = 0;
    const ProcessIdentity m_assistant;
    const std::string m_executable;
    bool m_answering = false;
    // One message, and one byte to tell a message too long for a request.
    // Wiped after every message.
    std::array<char, base::setup_handoff::kMaximumRequestSize + 1> m_message {};
    base::WeakPtrFactory<AssistantHandoffChannel> m_weak {this};
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SETUP_ASSISTANT_HANDOFF_CHANNEL_H_
