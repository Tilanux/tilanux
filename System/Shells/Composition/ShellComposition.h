// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Shells/Hosting/Shell.h"
#include "base/DBus.h"
#include "base/Timer.h"
#include "base/WeakPtr.h"

namespace tilanux::accelerators {
class AcceleratorController;
class DBusAcceleratorDelegate;
}

namespace tilanux::input {
class KeyboardSettings;
}

namespace tilanux::wm {
class Window;
}

namespace tilanux::shell {

class AppMenusView;
class ShellWindow;
class ControlCenter;
class DesktopShell;
class MenuBarWindow;
class Notifications;
class NotRespondingSheets;
class Osd;
class SecretPrompts;
class ScreenCapture;
struct ScreenCaptureServices;
class Wallpaper;

enum class Presentation { InstallationShell, DesktopShell };

// The compositor's parts the shell drives. Each outlives the shell.
struct CompositorBindings {
    accelerators::AcceleratorController *accelerators = nullptr;
    accelerators::DBusAcceleratorDelegate *acceleratorDelegate = nullptr;
    input::KeyboardSettings *keyboard = nullptr;
};

class ShellComposition;

struct ComposedShell {
    std::unique_ptr<Shell> shell;
    // Owned by `shell`.
    ShellComposition *composition = nullptr;
};

// Builds the shell outside the greeter: the installation presentation on the
// live medium, the desktop elsewhere.
ComposedShell composeShell(const ShellEnvironment &environment, ScreenCaptureServices capture, bool liveMedium,
                           bool publish, const CompositorBindings &bindings);

class ShellComposition final : public Component
{
public:
    ShellComposition(Shell &shell, ScreenCaptureServices capture, Presentation presentation, bool publish);
    ~ShellComposition() override;

    // Points the compositor's shell accelerators at the presentation's targets
    // and, in installation, shows the keyboard layout in the bar.
    void bindCompositor(const CompositorBindings &bindings);

    Wallpaper &wallpaper() const { return *m_wallpaper; }
    AppMenusView &menus() const { return *m_menus; }
    MenuBarWindow &bar() const { return *m_bar; }
    DesktopShell *desktop() const { return m_desktop.get(); }
    DesktopShell &activateDesktop();
    bool readyForStartup() const;
    void requestDesktop();
    std::function<void(DesktopShell &)> onDesktopReady;

private:
    void startInstallation();
    void finishRequest(bool success);
    void showRecovery(bool handoff);
    void retryInstaller();
    void checkInstaller();
    wm::Window *installerWindow() const;
    bool m_starting = true;

    Shell &m_shell;
    const bool m_publish;
    std::unique_ptr<Wallpaper> m_wallpaper;
    std::unique_ptr<Notifications> m_notifications;
    std::unique_ptr<Osd> m_osd;
    std::unique_ptr<NotRespondingSheets> m_sheets;
    std::unique_ptr<SecretPrompts> m_secrets;
    std::unique_ptr<ScreenCapture> m_capture;
    AppMenusView *m_menus = nullptr;
    std::unique_ptr<MenuBarWindow> m_bar;
    std::unique_ptr<ControlCenter> m_controls;
    std::vector<base::Subscription> m_subscriptions;
    std::unique_ptr<DesktopShell> m_desktop;
    std::unique_ptr<ShellWindow> m_recovery;
    std::unique_ptr<base::dbus::Object> m_live;
    base::dbus::NameWatch m_installerWatch;
    base::dbus::PendingCall m_credentials;
    std::string m_installer;
    uint32_t m_installerPid = 0;
    std::optional<base::dbus::MethodCall> m_request;
    base::Timer m_deadline;
    bool m_preparing = false;
    bool m_busy = false;
    base::dbus::NameWatch m_serviceWatch;
    base::dbus::Match m_jobChanged;
    base::dbus::PendingCall m_jobQuery;
    base::WeakPtrFactory<ShellComposition> m_weak {this};
};

} // namespace tilanux::shell
