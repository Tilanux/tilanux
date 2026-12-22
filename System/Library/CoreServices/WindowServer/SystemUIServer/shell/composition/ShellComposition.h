// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "shell/Shell.h"

namespace tilanux::shell {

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

class ShellComposition final : public Component
{
public:
    ShellComposition(Shell &shell, ScreenCaptureServices capture, Presentation presentation, bool publish);
    ~ShellComposition() override;

    Wallpaper &wallpaper() const { return *m_wallpaper; }
    MenuBarWindow &bar() const { return *m_bar; }
    DesktopShell *desktop() const { return m_desktop.get(); }
    DesktopShell &activateDesktop();

private:
    Shell &m_shell;
    const bool m_publish;
    std::unique_ptr<Wallpaper> m_wallpaper;
    std::unique_ptr<Notifications> m_notifications;
    std::unique_ptr<Osd> m_osd;
    std::unique_ptr<NotRespondingSheets> m_sheets;
    std::unique_ptr<SecretPrompts> m_secrets;
    std::unique_ptr<ScreenCapture> m_capture;
    std::unique_ptr<MenuBarWindow> m_bar;
    std::unique_ptr<ControlCenter> m_controls;
    std::vector<base::Subscription> m_subscriptions;
    std::unique_ptr<DesktopShell> m_desktop;
};

} // namespace tilanux::shell
