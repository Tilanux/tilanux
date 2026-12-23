// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Desktop/DesktopPresentation.h"

#include "runtime/MainLoop.h"
#include "runtime/Preferences.h"
#include "Shells/Notifications/Notifications.h"
#include "Shells/Wallpaper/Wallpaper.h"
#include "Shells/Clipboard/ClipboardHistory.h"
#include "Shells/Desktop/ClipboardPicker.h"
#include "Shells/Desktop/dock/Dock.h"
#include "Shells/Desktop/dock/DockWindow.h"
#include "Shells/Notifications/NotificationUI.h"
#include "Shells/Notifications/NotificationPopups.h"
#include "Shells/Desktop/launchpad/Launchpad.h"
#include "Shells/Desktop/launchpad/LaunchpadWindow.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

DesktopPresentation::DesktopPresentation(Shell &shell, Services services)
    : m_shell(shell)
    , m_wallpaper(services.wallpaper)
    , m_bar(services.bar)
    , m_requestDesktopSurface(std::move(services.requestDesktopSurface))
{
    auto dock = std::make_unique<Dock>(shell.bus(), shell.tasks(), shell.launcher(), preferencesFile("shell"));
    m_dock = std::make_unique<DockWindow>(&shell, std::move(dock));
    Dock &service = m_dock->dock();
    auto launchpad = std::make_unique<Launchpad>(shell.bus(), shell.tasks(), shell.launcher(),
                                                 &service, preferencesFile("shell"));
    m_launchpad = std::make_unique<LaunchpadWindow>(&shell, std::move(launchpad), &service, &m_wallpaper);
    service.applications().hideLaunchpad = [this] { m_launchpad->launchpad().hide(); };
    service.applications().toggleLaunchpad = [this] { toggleLaunchpad(); };
    service.minimizedWindows().hideLaunchpad = service.applications().hideLaunchpad;

    m_clipboard = std::make_unique<ClipboardPicker>(&shell, services.clipboard);
    m_notifications = std::make_unique<NotificationUi>(&shell, services.notifications);
    m_bar.addPanels(m_notifications.get());

    // Prepared out of view: nothing of the desktop shows before the commit
    // makes Desktop the active scope. Set in the turn the windows were made,
    // before any output frame.
    for (ShellWindow *window : {m_dock->window(), m_launchpad->window(), m_clipboard->window()}) {
        if (window)
            window->setPresentationScope(wm::PresentationScope::Desktop);
    }

    if (services.publish) {
        // The names are released when Dock and Launchpad go, so a later
        // desktop registers them again.
        service.registerService();
        m_launchpad->launchpad().registerService();
    }

    if (ShellWindow *window = m_dock->window())
        m_subscriptions.push_back(window->mappedChanged.connect([this] { checkReadiness(); }));
    m_subscriptions.push_back(m_wallpaper.judgementChanged.connect([this] { checkReadiness(); }));
    m_subscriptions.push_back(m_wallpaper.backgroundChanged.connect([this] { checkReadiness(); }));
    if (wm::WindowManager *manager = shell.windowManager()) {
        // Only the trusted Files connection can map a Desktop. Check after
        // windowAdded unwinds, before the next output frame.
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *window) {
            if (window->role() != wm::WindowRole::Desktop)
                return;
            core::mainLoop()->post([self = m_weak.getWeakPtr()] {
                if (self)
                    self->checkReadiness();
            });
        }));
    }
    if (m_requestDesktopSurface)
        m_requestDesktopSurface(true);
    core::mainLoop()->post([self = m_weak.getWeakPtr()] {
        if (self)
            self->checkReadiness();
    });
}

DesktopPresentation::~DesktopPresentation()
{
    m_weak.invalidateWeakPtrs();
    m_subscriptions.clear();
    // Files drops its desktop surface; a later desktop asks again.
    if (m_requestDesktopSurface)
        m_requestDesktopSurface(false);
    m_bar.removePanels(m_notifications.get());
    Dock &service = m_dock->dock();
    service.applications().hideLaunchpad = {};
    service.applications().toggleLaunchpad = {};
    service.minimizedWindows().hideLaunchpad = {};
}

bool DesktopPresentation::isReady() const
{
    return m_ready;
}

void DesktopPresentation::checkReadiness()
{
    if (m_ready || !m_wallpaper.isReady())
        return;
    ShellWindow *dock = m_dock->window();
    if (!dock || !dock->wmWindow())
        return;
    if (m_requestDesktopSurface) {
        const wm::WindowManager *manager = m_shell.windowManager();
        if (!manager)
            return;
        // Mapped, though out of view until the commit.
        bool surface = false;
        for (const wm::Window *window : manager->windows())
            surface |= window->role() == wm::WindowRole::Desktop && window->targetVisibility();
        if (!surface)
            return;
    }
    m_ready = true;
    readinessChanged();
}

std::optional<CaptureDock> DesktopPresentation::captureDock() const
{
    ShellWindow *window = m_dock->window();
    if (!window || !window->wmWindow())
        return std::nullopt;
    return CaptureDock {window->wmWindow(), m_dock->primaryGeometry(), m_dock->cornerRadius(),
                        m_dock->dock().settings().direction() == DockSettings::Bottom};
}

void DesktopPresentation::toggleLaunchpad()
{
    m_launchpad->launchpad().toggle();
}

void DesktopPresentation::toggleClipboard()
{
    m_clipboard->toggle();
}

void DesktopPresentation::focusNotification()
{
    m_notifications->popups().focusNext();
}

} // namespace tilanux::shell
