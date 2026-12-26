// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Shells/Setup/SessionHandoff.h"

#include <utility>

namespace tilanux::shell {

SessionHandoff::SessionHandoff(std::string greeterSocket)
    : m_backend(std::move(greeterSocket))
{
    m_subscriptions.push_back(m_backend.succeeded.connect([this] { finish(true, {}); }));
    m_subscriptions.push_back(m_backend.failed.connect([this](const std::string &message) {
        // Only the first failure is answered. Cancelling may fail again, on
        // a closed socket, and come back here with nothing left to answer.
        Done done = std::exchange(m_done, {});
        if (!done)
            return;
        // A conversation the display manager still holds is cancelled, so it
        // ends the handoff and shows the login screen.
        m_backend.reset();
        done(false, message);
    }));
}

SessionHandoff::~SessionHandoff()
{
    m_subscriptions.clear();
    m_done = {};
}

void SessionHandoff::handOff(const std::string &userName, auth::Secret password, Done done)
{
    if (m_requested) {
        password.clear();
        if (done)
            done(false, "The session was already handed over.");
        return;
    }
    m_requested = true;
    m_done = std::move(done);
    auth::LoginSession session;
    session.id = kSession;
    m_backend.setSession(session);
    // A socket that cannot be reached fails at once, through failed.
    m_backend.start();
    if (!m_done) {
        password.clear();
        return;
    }
    m_backend.authenticate(userName, std::move(password));
}

void SessionHandoff::finish(bool sessionStarted, const std::string &description)
{
    if (Done done = std::exchange(m_done, {}))
        done(sessionStarted, description);
}

} // namespace tilanux::shell
