// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Installation/InstallerConnection.h"

#include <utility>

#include "Shells/Hosting/ProcessIdentity.h"
#include "Shells/Hosting/Shell.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

namespace dbus = base::dbus;

namespace {

constexpr char kInstallerWindow[] = "org.tilanux.InstallerWindow";

bool isMainWindowCandidate(const wm::Window &window)
{
    return window.role() == wm::WindowRole::Normal && !window.isPopup() && !window.transientParent();
}

} // namespace

InstallerConnection::InstallerConnection(Shell &shell, std::string executable)
    : m_shell(shell)
    , m_executable(std::move(executable))
{
    if (wm::WindowManager *manager = shell.windowManager()) {
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) { windowAdded(window); }));
        m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *window) {
            if (m_process && window->processId() == m_process->pid)
                changed();
        }));
        // The installer is the whole installation session and never closes
        // on request. A restart or shut down, which the session manager
        // allows only while no installation runs, asks the utilities to quit
        // and ends the installer with the session.
        manager->setSessionWindows([this](const wm::Window *window) { return belongsToInstaller(*window); });
    }
    if (dbus::Connection *bus = shell.bus())
        m_watch = bus->watchName(kInstallerWindow, [this](const std::string &owner) { ownerChanged(owner); });
}

InstallerConnection::~InstallerConnection()
{
    if (wm::WindowManager *manager = m_shell.windowManager())
        manager->setSessionWindows({});
    m_subscriptions.clear();
    m_credentials.reset();
    m_authorizations.clear();
}

void InstallerConnection::ownerChanged(const std::string &owner)
{
    m_credentials.reset();
    m_verifying = false;
    m_owner = owner;
    m_process.reset();
    // Calls of the previous owner are refused.
    settleAuthorizations();
    if (!owner.empty()) {
        dbus::Proxy broker(m_shell.bus(), "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus");
        m_verifying = true;
        m_credentials = broker.callAsync("GetConnectionUnixProcessID", [this, owner](const dbus::Reply &reply) {
            if (owner != m_owner)
                return;
            m_verifying = false;
            if (const std::optional<uint32_t> pid = reply.value<uint32_t>())
                verified(*pid);
            settleAuthorizations();
        }, owner);
        if (m_credentials.isNull())
            m_verifying = false;
    }
    changed();
}

void InstallerConnection::authorize(const dbus::MethodCall &call, std::function<void(bool verified)> done)
{
    const std::string sender = call.message().sender();
    if (m_verifying && !m_owner.empty() && sender == m_owner) {
        m_authorizations.push_back({sender, std::move(done)});
        return;
    }
    done(isCaller(call));
}

void InstallerConnection::settleAuthorizations()
{
    // Answering may start a transition that reaches back here.
    for (Authorization &authorization : std::exchange(m_authorizations, {}))
        authorization.done(isVerifiedSender(authorization.sender));
}

bool InstallerConnection::isVerifiedSender(const std::string &sender) const
{
    return m_process && !m_owner.empty() && sender == m_owner && m_process->isRunning();
}

void InstallerConnection::verified(uint32_t pid)
{
    // Pinned by its start time: a PID reused later no longer matches the
    // window and caller checks.
    const std::optional<ProcessIdentity> process = ProcessIdentity::pin(pid, m_executable.c_str());
    if (!process)
        return;
    m_process = *process;
    changed();
}

void InstallerConnection::windowAdded(wm::Window *window)
{
    if (!isMainWindowCandidate(*window) || !runsExecutable(window->processId(), m_executable.c_str()))
        return;
    if (belongsToInstaller(*window))
        changed();
}

bool InstallerConnection::belongsToInstaller(const wm::Window &window) const
{
    return m_process && m_process->matches(window.processId());
}

bool InstallerConnection::isCaller(const dbus::MethodCall &call) const
{
    return isVerifiedSender(call.message().sender());
}

wm::Window *InstallerConnection::window() const
{
    const wm::WindowManager *manager = m_shell.windowManager();
    if (!manager || !m_process)
        return nullptr;
    for (wm::Window *window : manager->windows()) {
        if (isMainWindowCandidate(*window) && window->targetVisibility() && belongsToInstaller(*window))
            return window;
    }
    return nullptr;
}

} // namespace tilanux::shell
