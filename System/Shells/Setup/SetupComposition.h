// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_
#define TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_

#include <string>
#include <vector>

#include "Shells/Setup/SessionHandoff.h"
#include "Shells/Setup/SetupAssistantProcess.h"
#include "base/DBus.h"
#include "base/Signal.h"

namespace tilanux::wm {
class Window;
class WindowManager;
}

namespace tilanux::shell {

class Shell;

// The Setup role's composition. It starts the Setup Assistant itself, once
// the session's services daemon, whose appearance and language services the
// assistant uses, owns its name, and hosts the assistant's window, much as
// the Installation role hosts the installer, under the shared menu bar,
// indicators and wallpaper backdrop. It adds no Dock, Launchpad, desktop
// surface or utilities; the bar's Window menu lists the setup session's own
// windows because the compositor process holds only them.
//
// It performs the Session_Handoff the assistant it started asks for, through
// the display manager's greeter socket, which only this composition is given,
// and ends the setup session when the handoff fails.
class SetupComposition
{
public:
    // `greeterSocket` is the display manager's greeter socket; empty, the
    // handoff fails and the display manager is not reached.
    SetupComposition(Shell &shell, std::string greeterSocket);
    SetupComposition(const SetupComposition &) = delete;
    SetupComposition &operator=(const SetupComposition &) = delete;
    ~SetupComposition();

    // Ready once the assistant's window is mapped.
    bool isReady() const { return m_ready; }
    base::Signal<> readinessChanged;

private:
    void windowAdded(wm::Window *window);
    void handOff(const std::string &userName, auth::Secret password, SetupAssistantProcess::Reply reply);
    void handoffFailed(const std::string &description);

    // Outlives the composition; told which windows are the session's own.
    wm::WindowManager *m_windowManager = nullptr;
    SetupAssistantProcess m_assistant;
    SessionHandoff m_handoff;
    // The session manager, which ends the setup session after a failed
    // handoff.
    base::dbus::Proxy m_session;
    base::dbus::NameWatch m_services;
    bool m_ready = false;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_SETUP_SETUP_COMPOSITION_H_
