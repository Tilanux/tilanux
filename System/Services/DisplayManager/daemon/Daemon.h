// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <sys/types.h>
#include <vector>

#include "SetupState.h"

#include "base/DBus.h"
#include "base/Timer.h"

#include "Backgrounds.h"
#include "Config.h"
#include "GreeterServer.h"
#include "HelperProcess.h"
#include "State.h"

namespace dm {

// Whether `caller`, the uid the bus reports from the kernel (none when it
// cannot), may complete setup while `setupSession` is the uid of the setup
// session the daemon started and shows (none when no setup session is up):
// only that uid, and never root.
bool isSetupSessionCaller(std::optional<uid_t> caller, std::optional<uid_t> setupSession);

// Runs the login screen and the session on VTs of their own; see README.md.
class Daemon
{
public:
    explicit Daemon(Config config);
    ~Daemon();

    Daemon(const Daemon &) = delete;
    Daemon &operator=(const Daemon &) = delete;

    bool start();

    // org.tilanux.DisplayManager.SwitchToGreeter: called by the session
    // before it ends; replies once the login screen is up.
    void switchToGreeter(tilanux::base::dbus::MethodCall &call);
    // org.tilanux.DisplayManager.SetBackgroundPicture and SetBackgroundColor:
    // the caller's own desktop background, for the login screen to show.
    void setBackgroundPicture(tilanux::base::dbus::MethodCall &call);
    void setBackgroundColor(tilanux::base::dbus::MethodCall &call);
    // org.tilanux.DisplayManager.SetLanguage: the caller's locale environment,
    // for the login screen to follow.
    void setLanguage(tilanux::base::dbus::MethodCall &call);
    // org.tilanux.DisplayManager.CompleteSetup: called by the setup session
    // once its account exists. Removes the setup state after verifying that a
    // usable regular account exists, then permits the session's one handoff.
    // Only a caller isSetupSessionCaller accepts may call it.
    void completeSetup(tilanux::base::dbus::MethodCall &call);

private:
    // How far the setup session is towards handing its one login over. The
    // order is fixed: the setup state goes only once an account is verified,
    // and a login is handed over only once the state is gone, so a failed
    // handoff leads to the login screen and never back into setup.
    enum class SetupHandoff {
        // Setup is pending; the session may log nobody in.
        Refused,
        // CompleteSetup removed the setup state; one login may be asked for.
        Permitted,
        // That login was asked for; no other follows.
        Taken,
    };
    // The setup session in the login screen's place, by the uid it runs as.
    struct SetupSession {
        uid_t uid = 0;
        SetupHandoff handoff = SetupHandoff::Refused;
    };

    struct PendingStart {
        std::vector<std::string> command;
        std::vector<std::string> environment;
        bool autologin = false;
    };

    // Starts the configured user's session without the login screen, the first
    // time this boot; false when there is none to start.
    bool autologin();
    // The same without the once-per-boot check.
    bool startAutologin();
    // The login screen, or the setup session while setup is pending.
    void startGreeter();
    // The login screen's restart policy: back off, up to five seconds.
    void restartGreeterLater();
    void showGreeter();
    void stopGreeter();
    void returnToGreeter();
    void onGreeterFinished();
    void replySwitchRequests(bool switched);
    // The calling user's name; empty, with the call refused, when it cannot be told.
    std::string callerName(tilanux::base::dbus::MethodCall &call);

    void createSession(const std::string &username);
    void postAuthMessageResponse(const Json &response);
    void startSession(const std::vector<std::string> &command, const std::vector<std::string> &environment,
                      const std::string &session);
    void cancelSession();
    // The login the setup session asked for ended without a session: the
    // login screen replaces the setup session.
    void endFailedHandoff();
    void launchSession(PendingStart start);
    void onSessionFinished();

    // then(true) once logind has taken `vt` for the helper's session, then(false)
    // after a timeout; nothing runs once the helper is released.
    void whenControlled(HelperProcess *helper, int vt, std::function<void(bool)> then);
    // HelperProcess objects end in their own callbacks; they are destroyed later.
    void release(std::unique_ptr<HelperProcess> &helper);

    Config m_config;
    State m_state;
    Backgrounds m_backgrounds;
    tilanux::setup::SetupState m_setupState;
    GreeterServer m_server;
    tilanux::base::dbus::Connection *m_bus = nullptr;
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
    // The login screen's place: the login screen, or the setup session.
    std::unique_ptr<HelperProcess> m_greeter;
    // Engaged while m_greeter is the setup session.
    std::optional<SetupSession> m_setupSession;
    std::unique_ptr<HelperProcess> m_login;
    std::unique_ptr<HelperProcess> m_session;
    std::vector<std::unique_ptr<HelperProcess>> m_released;
    std::optional<PendingStart> m_pendingStart;
    std::vector<tilanux::base::dbus::MethodCall> m_switchRequests;
    tilanux::base::Timer m_greeterRestart;
    std::vector<std::unique_ptr<tilanux::base::Timer>> m_lingers;
    int m_greeterFailures = 0;
    bool m_greeterExpected = false;
    // The login screen has handed a login over and cannot take another.
    bool m_greeterSpent = false;
    bool m_restartGreeter = false;
    // The automatic login's session stayed up long enough to log in again
    // once it ends.
    bool m_relogin = false;
    bool m_bootSplash = false;
    bool m_stopping = false;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace dm
