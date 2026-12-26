// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "base/SetupHandoff.h"

namespace tilanux::base {
class EventLoop;
}

namespace tilanux::setup {

// The assistant's end of the handoff channel the Setup shell gave it
// (base/SetupHandoff.h): the one way the assistant asks for the
// Session_Handoff of the account it created (Requirement 16.5). The shell
// accepts the request only from the process it started (16.8) and performs
// the handoff through the display manager's greeter protocol and PAM.
//
// One request is sent, ever; its reply, or the channel closing, ends it.
class SessionHandoffClient
{
public:
    // The descriptor --handoff-fd names: a decimal descriptor above standard
    // error that is open and a sequenced-packet socket. None otherwise.
    static std::optional<int> adoptDescriptor(std::string_view text);

    // Takes `fd`, the assistant's end; -1 when the assistant was started
    // without one, which leaves the handoff unavailable.
    SessionHandoffClient(base::EventLoop& loop, int fd);
    ~SessionHandoffClient();
    SessionHandoffClient(const SessionHandoffClient&) = delete;
    SessionHandoffClient& operator=(const SessionHandoffClient&) = delete;

    // A request can be sent: the channel is open and none was sent.
    bool isAvailable() const { return m_fd >= 0 && !m_requested; }

    using Done = std::function<void(bool sessionStarted, const std::string& description)>;
    // Sends the request. The message is built in, and sent from, a buffer
    // that is wiped before this returns; the caller wipes `password` itself.
    // False, with `done` never run, when no request can be sent; otherwise
    // `done` runs once from the event loop with the shell's reply, or with a
    // failure when the channel closes before one arrives.
    bool request(std::string_view userName, std::string_view password, Done done);

private:
    void readReply();
    void finish(bool sessionStarted, const std::string& description);
    void close();

    base::EventLoop& m_loop;
    int m_fd = -1;
    int m_watch = 0;
    bool m_requested = false;
    Done m_done;
    std::array<char, base::setup_handoff::kMaximumReplySize + 1> m_reply {};
};

} // namespace tilanux::setup
