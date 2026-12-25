// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "Shells/Hosting/Shell.h"
#include "base/Signal.h"

namespace tilanux::core {
enum class SessionRole;
}

namespace tilanux::accelerators {
class AcceleratorController;
class DBusAcceleratorDelegate;
}

namespace tilanux::input {
class KeyboardSettings;
}

namespace tilanux::shell {

class AppMenusView;
class ClipboardHistory;
class ControlCenter;
class DesktopPresentation;
class InstallationComposition;
class InstallerConnection;
class MenuBarWindow;
class Notifications;
class NotRespondingSheets;
class Osd;
class SecretPrompts;
class ScreenCapture;
struct ScreenCaptureServices;
class SetupComposition;
class Wallpaper;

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

// Builds the one shell composition of `role` outside the greeter: Desktop,
// Installation or Setup. The role is fixed for the process's life; there is no
// run-time switch between compositions. The Login role's greeter composes its
// own shell and does not reach here.
ComposedShell composeShell(const ShellEnvironment &environment, ScreenCaptureServices capture,
                           core::SessionRole role, bool publish, const CompositorBindings &bindings);

// Owns the components every role shares (wallpaper, menu bar and its
// indicators, notifications service, clipboard history, OSD, prompts, capture,
// not-responding sheets) and, for its role, the one composition built on them:
// the desktop presentation, the installation composition, or the setup
// composition.
class ShellComposition final : public Component
{
public:
    ShellComposition(Shell &shell, ScreenCaptureServices capture, core::SessionRole role, bool publish);
    ~ShellComposition() override;

    // Routes the compositor's shell accelerators here once.
    void bindCompositor(const CompositorBindings &bindings);

    Wallpaper &wallpaper() const { return *m_wallpaper; }
    AppMenusView &menus() const { return *m_menus; }
    MenuBarWindow &bar() const { return *m_bar; }
    // Null unless the Desktop role is composed.
    DesktopPresentation *desktop() const { return m_desktop.get(); }
    // The startup cover may lift: the role's composition is ready and the
    // wallpaper is drawn.
    bool readyForStartup() const;

private:
    Shell &m_shell;
    core::SessionRole m_role;
    std::unique_ptr<Wallpaper> m_wallpaper;
    std::unique_ptr<Notifications> m_notifications;
    std::unique_ptr<Osd> m_osd;
    std::unique_ptr<NotRespondingSheets> m_sheets;
    std::unique_ptr<SecretPrompts> m_secrets;
    std::unique_ptr<ScreenCapture> m_capture;
    AppMenusView *m_menus = nullptr;
    std::unique_ptr<MenuBarWindow> m_bar;
    std::unique_ptr<ControlCenter> m_controls;
    std::unique_ptr<ClipboardHistory> m_clipboard;
    // Exactly one of these, by role.
    std::unique_ptr<DesktopPresentation> m_desktop;
    std::unique_ptr<InstallerConnection> m_installer;
    std::unique_ptr<InstallationComposition> m_installation;
    std::unique_ptr<SetupComposition> m_setup;
    accelerators::AcceleratorController *m_accelerators = nullptr;
    accelerators::DBusAcceleratorDelegate *m_acceleratorDelegate = nullptr;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell
