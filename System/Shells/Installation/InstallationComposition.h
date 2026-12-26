// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_INSTALLATION_INSTALLATION_COMPOSITION_H_
#define TILANUX_SHELL_INSTALLATION_INSTALLATION_COMPOSITION_H_

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/Signal.h"
#include "base/WeakPtr.h"

namespace tilanux::ui {
class AlertView;
}

namespace tilanux::shell {

class InstallerConnection;
class Shell;
class ShellWindow;

// The Installation role's composition: the installer's window and the Terminal
// and Disk Utility windows stacked over it. It anchors the utility stack to
// the installer's window, launches the utilities through compositor-issued
// activation tokens, for the bar's Terminal heading and for the verified
// installer through org.tilanux.InstallationShell. It hosts no Dock,
// Launchpad, desktop surface or desktop presentation switch.
class InstallationComposition
{
public:
    // Starts the utility `id` with `token` in its activation environment and
    // reports whether it started; `done` may run after this is gone.
    using UtilityLauncher = std::function<void(const std::string &id, std::string token,
                                               std::function<void(bool started)> done)>;

    struct Services {
        InstallerConnection &installer;
        // The session runtime's launch of a system utility in the compositor;
        // a stand-in in tests.
        UtilityLauncher launchUtility;
    };

    InstallationComposition(Shell &shell, Services services);
    InstallationComposition(const InstallationComposition &) = delete;
    InstallationComposition &operator=(const InstallationComposition &) = delete;
    ~InstallationComposition();

    // Ready once the installer's window is mapped.
    bool isReady() const { return m_ready; }
    base::Signal<> readinessChanged;

    // The bar's Terminal heading: a terminal over the installer, or an alert
    // when it cannot start.
    void openTerminal();

    // tilanux-terminal or tilanux-disk-utility only, joining the utility stack
    // over the installer through a token the compositor issues for it.
    // `done` reports whether it started; it may run after this is gone.
    bool launchUtility(const std::string &id, std::function<void(bool started)> done);

    // Publishes org.tilanux.InstallationShell (base/InstallationShell.h), the
    // installer's one way to open a utility in the stack above its window.
    // Its calls are answered only for the verified installer.
    bool registerService();

private:
    void launchUtilityCall(base::dbus::MethodCall &call);

    void installerChanged();
    void checkReadiness();
    void present(ShellWindow &window, std::unique_ptr<ui::AlertView> alert);
    void showNotice(const std::string &title);

    Shell &m_shell;
    InstallerConnection &m_installer;
    const UtilityLauncher m_launchUtility;
    bool m_ready = false;
    std::unique_ptr<ShellWindow> m_notice;
    std::unique_ptr<base::dbus::Object> m_service;
    std::vector<base::Subscription> m_subscriptions;
    base::WeakPtrFactory<InstallationComposition> m_weak {this};
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_INSTALLATION_INSTALLATION_COMPOSITION_H_
