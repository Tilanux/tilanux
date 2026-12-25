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
class MenuBarWindow;
class Notifications;
class NotRespondingSheets;
class Osd;
class SecretPrompts;
class ScreenCapture;
struct ScreenCaptureServices;
class ShellTransition;
class Wallpaper;

// The compositor's parts the shell drives. Each outlives the shell.
struct CompositorBindings {
    accelerators::AcceleratorController *accelerators = nullptr;
    accelerators::DBusAcceleratorDelegate *acceleratorDelegate = nullptr;
    input::KeyboardSettings *keyboard = nullptr;
    // True while the lock or login screen is shown.
    std::function<bool()> securePresentation;
};

class ShellComposition;

struct ComposedShell {
    std::unique_ptr<Shell> shell;
    // Owned by `shell`.
    ShellComposition *composition = nullptr;
};

// Builds the shell outside the greeter for the given role. For now the
// Installation role builds the installation presentation and every other role
// builds the desktop; task 2.2 replaces this with one composition per role.
ComposedShell composeShell(const ShellEnvironment &environment, ScreenCaptureServices capture,
                           core::SessionRole role, bool publish, const CompositorBindings &bindings);

// Owns the components both presentations share (wallpaper, menu bar and its
// indicators, notifications service, clipboard history, OSD, prompts,
// capture, not-responding sheets) and the transition between presentations.
class ShellComposition final : public Component
{
public:
    // The Installation role starts in the installation presentation, which can
    // move to the desktop and back; every other role commits the desktop at
    // once. Task 2.2 removes the presentation switch.
    ShellComposition(Shell &shell, ScreenCaptureServices capture, core::SessionRole role, bool publish);
    ~ShellComposition() override;

    // Routes the compositor's shell accelerators here once. Each checks the
    // committed presentation when it is invoked; none holds a presentation.
    void bindCompositor(const CompositorBindings &bindings);

    Wallpaper &wallpaper() const { return *m_wallpaper; }
    AppMenusView &menus() const { return *m_menus; }
    MenuBarWindow &bar() const { return *m_bar; }
    ShellTransition &transition() const { return *m_transition; }
    // Null unless the desktop is the committed presentation.
    DesktopPresentation *desktop() const;
    // The startup cover may lift: a presentation is committed and the
    // wallpaper is ready.
    bool readyForStartup() const;

private:
    Shell &m_shell;
    std::unique_ptr<Wallpaper> m_wallpaper;
    std::unique_ptr<Notifications> m_notifications;
    std::unique_ptr<Osd> m_osd;
    std::unique_ptr<NotRespondingSheets> m_sheets;
    std::unique_ptr<SecretPrompts> m_secrets;
    std::unique_ptr<ScreenCapture> m_capture;
    AppMenusView *m_menus = nullptr;
    std::unique_ptr<MenuBarWindow> m_bar;
    std::unique_ptr<ControlCenter> m_controls;
    // The session's: it survives every switch of presentation.
    std::unique_ptr<ClipboardHistory> m_clipboard;
    std::unique_ptr<ShellTransition> m_transition;
    accelerators::AcceleratorController *m_accelerators = nullptr;
    accelerators::DBusAcceleratorDelegate *m_acceleratorDelegate = nullptr;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell
