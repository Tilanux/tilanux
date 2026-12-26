// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.

#ifndef PROCESSMANAGER_H
#define PROCESSMANAGER_H

#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/Process.h"
#include "base/Signal.h"
#include "base/Timer.h"

#include "SessionRole.h"

class XwaylandEnvironment;
class CompositorProcess;
class ShellConnection;
class ShellProcess;
class RestartPolicy;
struct Publisher;

class ProcessManager
{
public:
    // `greeterSocket` is given to the compositor alone; empty for a role
    // whose compositor hands no login over.
    explicit ProcessManager(SessionRole role = SessionRole::Desktop, std::string greeterSocket = {});
    ~ProcessManager();

    enum class Ending {
        Logout,
        Restart,
        Shutdown,
    };

    void start();
    void logout();

    // Asks every application to quit, as Quit asks one, and runs `then` once
    // all have. One that cancels or stops responding keeps the session going,
    // and the user is told which. `then` returns false when the session goes on
    // after all, as after a refused restart.
    void endAfterApplications(Ending ending, std::function<bool()> then, std::function<void()> cancelled = {});

    // What logout does once the display manager has been told, for when it or
    // the system is the one ending the session.
    void endSession(bool behindLoginScreen = false);

    void startDesktopProcess();
    void startDaemonProcess();
    void loadAutoStartProcess();

private:
    void leave();
    // The rest of endSession once the applications are gone or the moment
    // given them is over: the compositor outlives them.
    void finishEnding(bool behindLoginScreen);
    void stopSessionProcesses(bool behindLoginScreen);
    void notifyEndingStopped(Ending ending, const std::string &outcome, const std::string &applicationId);
    void startAfterCompositorReady();
    void publishXwaylandEnvironment(bool startDesktop);
    void startShell();
    void onShellFinished(int code, bool crashed);
    // Started once and restarted by the same bounded rule as the shell.
    void startCoreProcess(const std::string& program, const std::vector<std::string>& arguments = {});
    void stopRestarts();
    void stopShellAndDaemons();
    void stopProcesses(std::map<std::string, std::unique_ptr<tilanux::base::Process>>& processes);

private:
    std::unique_ptr<XwaylandEnvironment> m_xwaylandEnvironment;
    std::unique_ptr<CompositorProcess> m_compositorProcess;
    std::unique_ptr<ShellConnection> m_shellConnection;
    std::unique_ptr<ShellProcess> m_shellProcess;
    std::unique_ptr<RestartPolicy> m_shellRestart;
    tilanux::base::dbus::NameWatch m_servicesWatch;
    tilanux::base::Timer m_servicesTimeout;
    tilanux::base::dbus::PendingCall m_quitAllCall;
    tilanux::base::dbus::PendingCall m_applicationsCall;
    tilanux::base::Timer m_applicationsPoll;
    std::chrono::steady_clock::time_point m_applicationsDeadline;
    tilanux::base::Subscription m_registryChanged;
    tilanux::base::Timer m_autostartTimer;
    tilanux::base::Timer m_exitTimer;
    std::vector<std::unique_ptr<Publisher>> m_publishers;
    const SessionRole m_role;
    const std::string m_greeterSocket;
    bool m_started = false;
    bool m_compositorReady = false;
    bool m_desktopStarted = false;
    bool m_loggingOut = false;
    bool m_ending = false;
    std::string m_waylandSocket;
    std::string m_controlSocket;
    std::map<std::string, std::unique_ptr<tilanux::base::Process>> m_coreProcesses;
    std::map<std::string, std::unique_ptr<RestartPolicy>> m_restartPolicies;
};

#endif // PROCESSMANAGER_H
