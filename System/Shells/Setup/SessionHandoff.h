// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SETUP_SESSION_HANDOFF_H_
#define TILANUX_SHELL_SETUP_SESSION_HANDOFF_H_

#include <functional>
#include <string>
#include <vector>

#include "auth/GreetdBackend.h"
#include "auth/Secret.h"
#include "base/Signal.h"

namespace tilanux::shell {

// The Session_Handoff of the account setup created (Requirement 16.5): its
// name and password, authenticated through the display manager's greeter
// protocol and PAM, and its default session started in the setup session's
// place. The greeter protocol is the login screen's own, GreetdBackend; this
// adds none of its own.
//
// The display manager permits one handoff, after CompleteSetup removed the
// setup state; so does this, and it never tries again. When the handoff
// fails once the request reached the display manager, the display manager
// shows the login screen (16.6); the conversation is cancelled here so it
// learns of a failure it did not see.
class SessionHandoff
{
public:
    // The display manager's default session, the only one it starts for the
    // setup session.
    static constexpr char kSession[] = "tilanux-wayland";

    // `greeterSocket` is the display manager's greeter socket.
    explicit SessionHandoff(std::string greeterSocket);
    SessionHandoff(const SessionHandoff &) = delete;
    SessionHandoff &operator=(const SessionHandoff &) = delete;
    ~SessionHandoff();

    using Done = std::function<void(bool sessionStarted, const std::string &description)>;

    // Hands `userName` over with `password`, which the greeter backend wipes
    // once sent. `done` runs once, from the event loop or at once, unless
    // this goes first. Refused after the first request.
    void handOff(const std::string &userName, auth::Secret password, Done done);

    bool wasRequested() const { return m_requested; }

private:
    void finish(bool sessionStarted, const std::string &description);

    auth::GreetdBackend m_backend;
    bool m_requested = false;
    Done m_done;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SETUP_SESSION_HANDOFF_H_
