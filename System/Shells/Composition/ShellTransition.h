// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_COMPOSITION_SHELL_TRANSITION_H_
#define TILANUX_SHELL_COMPOSITION_SHELL_TRANSITION_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "base/DBus.h"
#include "base/Signal.h"
#include "base/Timer.h"
#include "base/WeakPtr.h"
#include "Shells/Composition/PresentationTransition.h"

namespace tilanux::shell {

class AppMenusView;
class ClipboardHistory;
class DesktopPresentation;
class InstallationJobWatch;
class InstallationPresentation;
class InstallerConnection;
class MenuBarWindow;
class Notifications;
class Shell;
class Wallpaper;

// Owns the presentation state of the one live session and the compositions
// it moves between. A destination is prepared while the source stays in use,
// committed in one turn (scope, bar and menus, wallpaper and banners, focus),
// and the source is retired on a later turn. On an installed system the
// desktop is committed at once and no live interface exists.
//
// org.tilanux.LiveShell at /LiveShell is published only on the live medium.
// Requests that change the presentation are taken only from the verified
// installer; Files may ask whether its desktop surface is wanted.
class ShellTransition
{
public:
    // The components both presentations share. Each outlives this.
    struct SharedComponents {
        Wallpaper &wallpaper;
        Notifications &notifications;
        MenuBarWindow &bar;
        AppMenusView &menus;
        ClipboardHistory &clipboard;
    };

    // `live` starts in the installation presentation; `publish` registers the
    // presentations' bus services.
    ShellTransition(Shell &shell, SharedComponents components, bool live, bool publish);
    ShellTransition(const ShellTransition &) = delete;
    ShellTransition &operator=(const ShellTransition &) = delete;
    ~ShellTransition();

    // True while the lock or login screen is shown: no transition starts.
    void setSecurePresentation(std::function<bool()> securePresentation);

    PresentationState state() const { return m_model.state(); }
    // Committed and pending generations, for diagnostics and tests.
    const PresentationTransition &model() const { return m_model; }
    // Null unless the desktop is the committed presentation.
    DesktopPresentation *desktop() const;
    // Null unless installation is the committed presentation.
    InstallationPresentation *installation() const;
    JobState job() const;

    // Try Tilanux from the shell's own bar or recovery surface: the installer
    // confirms it when it is there, otherwise the desktop is requested.
    void tryDesktop();

private:
    void request(Destination destination, std::optional<base::dbus::MethodCall> call);
    void begin(Destination destination, uint32_t generation);
    void readinessChanged(uint32_t generation);
    void commit(Destination destination, uint32_t generation);
    void abort(uint32_t generation);
    void retire();
    void applyPolicy(Destination destination);
    void finishWaiters(bool committed);
    void jobChanged(JobState job);
    void installerChanged();
    void publishLiveShell();
    void notifyInstallationUnavailable();
    bool securePresentation() const { return m_securePresentation && m_securePresentation(); }

    Shell &m_shell;
    SharedComponents m_components;
    const bool m_live;
    const bool m_publish;
    std::function<bool()> m_securePresentation;
    PresentationTransition m_model;
    // Live only: they follow the installer and its job across presentations.
    std::unique_ptr<InstallerConnection> m_installer;
    std::unique_ptr<InstallationJobWatch> m_job;
    bool m_installerOwned = false;
    std::unique_ptr<base::dbus::Object> m_liveShell;
    // At most the committed presentation and the one being prepared.
    std::unique_ptr<InstallationPresentation> m_installation;
    std::unique_ptr<DesktopPresentation> m_desktop;
    base::Subscription m_readiness;
    base::Subscription m_wallpaperReadiness;
    // Requests joined to the pending generation, answered at its commit or abort.
    std::vector<base::dbus::MethodCall> m_waiters;
    // Detects a destination that never became ready; it never orders anything.
    base::Timer m_deadline;
    std::vector<base::Subscription> m_subscriptions;
    base::WeakPtrFactory<ShellTransition> m_weak {this};
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_COMPOSITION_SHELL_TRANSITION_H_
