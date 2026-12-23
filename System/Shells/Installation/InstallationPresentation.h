// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_INSTALLATION_INSTALLATION_PRESENTATION_H_
#define TILANUX_SHELL_INSTALLATION_INSTALLATION_PRESENTATION_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/Signal.h"
#include "base/Timer.h"
#include "base/WeakPtr.h"

namespace tilanux::ui {
class AlertView;
}

namespace tilanux::shell {

class InstallerConnection;
class Shell;
class ShellWindow;

// The installation composition: the installer's window and the utilities it
// opened, the installation command set and the recovery surface shown while
// the installer is unavailable. Made when a transition to it begins and
// destroyed when it is retired; the installer process and its window outlive
// it, suspended by the Installation scope while the desktop is shown.
class InstallationPresentation
{
public:
    struct Services {
        InstallerConnection &installer;
        // Try Tilanux from the bar or the recovery surface.
        std::function<void()> tryDesktop;
    };

    InstallationPresentation(Shell &shell, Services services);
    InstallationPresentation(const InstallationPresentation &) = delete;
    InstallationPresentation &operator=(const InstallationPresentation &) = delete;
    ~InstallationPresentation();

    // Ready once the installer's window is mapped in the Installation scope
    // and, with `handshake`, the installer reported `generation` restored. At
    // the live boot there is no handshake, and the recovery surface showing in
    // the installer's place is ready too.
    void prepare(uint32_t generation, bool handshake);
    void installerPrepared(uint32_t generation);
    bool isReady() const { return m_ready; }
    base::Signal<> readinessChanged;

    // In the commit's turn, after the Installation scope is shown.
    void commit();
    bool isCommitted() const { return m_committed; }

    // The installer is unavailable: Retry or Try Tilanux. `handoff` reports a
    // desktop that could not start.
    void showRecovery(bool handoff);
    bool isRecoveryShown() const;

    // The bar's Terminal heading: a terminal over the installer, or an alert
    // when it cannot start.
    void openTerminal();

    // tilanux-terminal or tilanux-disk-utility only, joining the utility stack
    // over the installer through a token the compositor issues for it.
    // `done` reports whether it started; it may run after this is gone.
    bool launchUtility(const std::string &id, std::function<void(bool started)> done);

private:
    void installerChanged();
    void checkReadiness();
    void retry();
    void present(ShellWindow &window, std::unique_ptr<ui::AlertView> alert);
    void showNotice(const std::string &title);

    Shell &m_shell;
    InstallerConnection &m_installer;
    std::function<void()> m_tryDesktop;
    uint32_t m_generation = 0;
    bool m_handshake = false;
    std::optional<uint32_t> m_prepared;
    bool m_ready = false;
    bool m_committed = false;
    bool m_hadOwner = false;
    std::unique_ptr<ShellWindow> m_recovery;
    std::unique_ptr<ShellWindow> m_notice;
    // Detects an installer that Retry started but that never showed a window.
    base::Timer m_retryDeadline;
    std::vector<base::Subscription> m_subscriptions;
    base::WeakPtrFactory<InstallationPresentation> m_weak {this};
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_INSTALLATION_INSTALLATION_PRESENTATION_H_
