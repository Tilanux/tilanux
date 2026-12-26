// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_AUTH_GREETD_BACKEND_H
#define TILANUX_AUTH_GREETD_BACKEND_H
#include "auth/AuthBackend.h"
#include "base/JSON.h"
#include "base/Timer.h"

#include <string_view>

namespace tilanux::base {
class EventLoop;
}

namespace tilanux::auth {
class GreetdBackend : public AuthBackend
{
public:
    // `socketPath` is the display manager's greeter socket, which the
    // compositor took out of its environment (GREETD_SOCK) at start.
    explicit GreetdBackend(std::string socketPath);
    ~GreetdBackend() override;

    std::string defaultUserName() const override { return lastLoginUser(); }

    void start() override;
    void authenticate(const std::string &userName, Secret secret) override;
    void reset() override;

    void accept() override { }

    void setSession(const LoginSession &session) override { m_session = session; }

private:
    enum class Phase {
        Idle,
        Authenticating,
        Cancelling,
        Starting,
        Complete
    };
    // Members are written in the order given, not sorted.
    void send(const base::json::Value &request);
    // The answer to a secret prompt, serialized straight from the pending
    // secret so that no JSON value ever holds a copy of it.
    void sendSecret();
    void queue(std::string_view frame);
    void flush();
    void readResponses();
    void handleResponse(const base::json::Value &response);
    void createSession();
    void closeSocket();
    void clearOutput();
    void fail();
    base::EventLoop &m_loop;
    std::string m_socketPath;
    int m_socket = -1;
    int m_watch = 0;
    base::Timer m_timeout;
    std::string m_buffer;
    // Written but not all sent yet, from m_outputSent on; it may hold a
    // secret, so it is wiped once sent and never left behind in storage it
    // outgrew.
    std::string m_output;
    size_t m_outputSent = 0;
    std::string m_userName;
    Secret m_pending;
    LoginSession m_session;
    Phase m_phase = Phase::Idle;
    bool m_sessionOpen = false;
    bool m_retry = false;
};
} // namespace tilanux::auth
#endif
