// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/composition/DesktopShell.h"

#include "core/Preferences.h"
#include "input/Seat.h"
#include "Shells/notification/Notifications.h"
#include "Shells/wallpaper/Wallpaper.h"
#include "Shells/clipboard/ClipboardHistory.h"
#include "Shells/clipboard/ClipboardPicker.h"
#include "Shells/dock/Dock.h"
#include "Shells/dock/DockWindow.h"
#include "Shells/notification/NotificationUI.h"
#include "Shells/notification/NotificationPopups.h"
#include "Shells/launchpad/Launchpad.h"
#include "Shells/launchpad/LaunchpadWindow.h"
#include "Shells/ShellWindow.h"
#include "Shells/menubar/MenuBarWindow.h"

namespace tilanux::shell {

DesktopShell::DesktopShell(Shell &shell, Wallpaper &wallpaper, MenuBarWindow &bar,
                           Notifications &notifications, bool publish)
    : m_bar(bar)
{
    auto dock = std::make_unique<Dock>(shell.bus(), shell.tasks(), shell.launcher(), preferencesFile("shell"));
    m_dock = std::make_unique<DockWindow>(&shell, std::move(dock));
    Dock &service = m_dock->dock();
    auto launchpad = std::make_unique<Launchpad>(shell.bus(), shell.tasks(), shell.launcher(),
                                                 &service, preferencesFile("shell"));
    m_launchpad = std::make_unique<LaunchpadWindow>(&shell, std::move(launchpad), &service, &wallpaper);
    service.applications().hideLaunchpad = [this] { m_launchpad->launchpad().hide(); };
    service.applications().toggleLaunchpad = [this] { toggleLaunchpad(); };
    service.minimizedWindows().hideLaunchpad = service.applications().hideLaunchpad;

    m_clipboard = std::make_unique<ClipboardPicker>(
            &shell, std::make_unique<ClipboardHistory>(shell.bus(), *shell.seat()->selection()));
    m_notifications = std::make_unique<NotificationUi>(&shell, notifications);
    m_bar.addPanels(m_notifications.get());
    if (publish) {
        service.registerService();
        m_clipboard->history().registerService();
        m_launchpad->launchpad().registerService();
    }
}

DesktopShell::~DesktopShell()
{
    m_bar.removePanels(m_notifications.get());
    Dock &service = m_dock->dock();
    service.applications().hideLaunchpad = {};
    service.applications().toggleLaunchpad = {};
    service.minimizedWindows().hideLaunchpad = {};
}

std::optional<CaptureDock> DesktopShell::captureDock() const
{
    ShellWindow *window = m_dock->window();
    if (!window || !window->wmWindow())
        return std::nullopt;
    return CaptureDock {window->wmWindow(), m_dock->primaryGeometry(), m_dock->cornerRadius(),
                        m_dock->dock().settings().direction() == DockSettings::Bottom};
}

void DesktopShell::toggleLaunchpad()
{
    m_launchpad->launchpad().toggle();
}

void DesktopShell::toggleClipboard()
{
    m_clipboard->toggle();
}

void DesktopShell::focusNotification()
{
    m_notifications->popups().focusNext();
}

} // namespace tilanux::shell
