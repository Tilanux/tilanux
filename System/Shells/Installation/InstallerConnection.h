// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_INSTALLATION_INSTALLER_CONNECTION_H_
#define TILANUX_SHELL_INSTALLATION_INSTALLER_CONNECTION_H_

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/Signal.h"

namespace tilanux::wm {
class Window;
}

namespace tilanux::shell {

class Shell;

// The live session's installer. It is the owner of org.tilanux.InstallerWindow
// whose process the kernel reports running /usr/bin/tilanux-installer, pinned
// by its start time against PID reuse; only that connection may drive the
// LiveShell interface. Lives for the whole live session, across presentations.
//
// Every top-level window of a process running the installer executable is put
// in the Installation scope when it maps, from the client's kernel
// credentials, never from its app id or title. That only keeps the window out
// of the desktop; it grants nothing.
class InstallerConnection
{
public:
    explicit InstallerConnection(Shell &shell);
    InstallerConnection(const InstallerConnection &) = delete;
    InstallerConnection &operator=(const InstallerConnection &) = delete;
    ~InstallerConnection();

    // Someone owns the name, verified or not yet.
    bool hasOwner() const { return !m_owner.empty(); }
    bool isVerified() const { return m_process.has_value(); }
    // Sent by the verified installer, still the same process.
    bool isCaller(const base::dbus::MethodCall &call) const;
    // Calls `done` with isCaller(call): at once, or, for a call from the
    // owner whose verification is still in flight, as that verification ends.
    // A freshly started installer asks before its credentials are read.
    // Dropped unanswered with this object.
    void authorize(const base::dbus::MethodCall &call, std::function<void(bool verified)> done);
    // The verified installer's main window while it is mapped; null otherwise.
    wm::Window *window() const;

    // The owner, its verification or its main window changed.
    base::Signal<> changed;

private:
    struct Process {
        uint32_t pid = 0;
        uint64_t startTime = 0;
    };

    struct Authorization {
        std::string sender;
        std::function<void(bool verified)> done;
    };

    void ownerChanged(const std::string &owner);
    void verified(uint32_t pid);
    void settleAuthorizations();
    bool isVerifiedSender(const std::string &sender) const;
    void windowAdded(wm::Window *window);
    bool belongsToInstaller(const wm::Window &window) const;

    Shell &m_shell;
    base::dbus::NameWatch m_watch;
    base::dbus::PendingCall m_credentials;
    bool m_verifying = false;
    std::string m_owner;
    std::optional<Process> m_process;
    std::vector<Authorization> m_authorizations;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_INSTALLATION_INSTALLER_CONNECTION_H_
