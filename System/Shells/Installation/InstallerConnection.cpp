// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Installation/InstallerConnection.h"

#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <utility>

#include "Shells/Hosting/Shell.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

namespace dbus = base::dbus;

namespace {

constexpr char kInstallerWindow[] = "org.tilanux.InstallerWindow";
constexpr char kInstallerExecutable[] = "/usr/bin/tilanux-installer";

std::string procPath(int64_t pid, const char *entry)
{
    return "/proc/" + std::to_string(pid) + "/" + entry;
}

bool runsInstaller(int64_t pid)
{
    if (pid <= 0)
        return false;
    std::error_code error;
    return std::filesystem::equivalent(procPath(pid, "exe"), kInstallerExecutable, error);
}

// Field 22 of /proc/<pid>/stat: clock ticks after boot, unique to one process
// of a PID. The command name before it may hold spaces and parentheses.
std::optional<uint64_t> processStartTime(int64_t pid)
{
    if (pid <= 0)
        return std::nullopt;
    std::ifstream file(procPath(pid, "stat"));
    const std::string stat((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const size_t name = stat.rfind(')');
    if (name == std::string::npos)
        return std::nullopt;
    std::istringstream fields(stat.substr(name + 1));
    std::string field;
    // Fields 3 to 21 come first.
    for (int index = 3; index <= 22; ++index) {
        if (!(fields >> field))
            return std::nullopt;
    }
    uint64_t ticks = 0;
    const auto [end, error] = std::from_chars(field.data(), field.data() + field.size(), ticks);
    if (error != std::errc() || end != field.data() + field.size())
        return std::nullopt;
    return ticks;
}

bool isMainWindowCandidate(const wm::Window &window)
{
    return window.role() == wm::WindowRole::Normal && !window.isPopup() && !window.transientParent();
}

} // namespace

InstallerConnection::InstallerConnection(Shell &shell)
    : m_shell(shell)
{
    if (wm::WindowManager *manager = shell.windowManager()) {
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) { windowAdded(window); }));
        m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *window) {
            if (m_process && window->processId() == m_process->pid)
                changed();
        }));
    }
    if (dbus::Connection *bus = shell.bus())
        m_watch = bus->watchName(kInstallerWindow, [this](const std::string &owner) { ownerChanged(owner); });
}

InstallerConnection::~InstallerConnection()
{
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
    return m_process && !m_owner.empty() && sender == m_owner
            && processStartTime(m_process->pid) == m_process->startTime;
}

void InstallerConnection::verified(uint32_t pid)
{
    // The start time is read before the executable: a PID reused in between
    // changes it, and the window and caller checks then no longer match.
    const std::optional<uint64_t> startTime = processStartTime(pid);
    if (!startTime || !runsInstaller(pid) || processStartTime(pid) != startTime)
        return;
    m_process = Process {pid, *startTime};
    changed();
}

void InstallerConnection::windowAdded(wm::Window *window)
{
    if (!isMainWindowCandidate(*window) || !runsInstaller(window->processId()))
        return;
    // Hidden from the desktop from its first frame; dialogs follow it.
    window->setPresentationScope(wm::PresentationScope::Installation);
    if (belongsToInstaller(*window))
        changed();
}

bool InstallerConnection::belongsToInstaller(const wm::Window &window) const
{
    return m_process && window.processId() == m_process->pid
            && processStartTime(window.processId()) == m_process->startTime;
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
        if (isMainWindowCandidate(*window) && window->targetVisibility()
            && window->presentationScope() == wm::PresentationScope::Installation && belongsToInstaller(*window))
            return window;
    }
    return nullptr;
}

} // namespace tilanux::shell
