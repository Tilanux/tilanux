// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_DESKTOP_DESKTOP_PRESENTATION_H_
#define TILANUX_SHELL_DESKTOP_DESKTOP_PRESENTATION_H_

#include <functional>
#include <memory>
#include <vector>

#include "base/Signal.h"
#include "base/WeakPtr.h"
#include "Shells/ScreenCapture/ScreenCapture.h"

namespace tilanux::shell {

class ClipboardHistory;
class ClipboardPicker;
class DockWindow;
class LaunchpadWindow;
class MenuBarWindow;
class Notifications;
class NotificationUi;
class Wallpaper;

// The desktop composition: the Dock, Launchpad, the clipboard picker, the
// desktop's notification UI and the Files desktop surface. It is made when a
// transition to the desktop begins and destroyed when the desktop is retired;
// its windows stay in the Desktop scope, out of view until it is committed.
class DesktopPresentation
{
public:
    struct Services {
        Wallpaper &wallpaper;
        MenuBarWindow &bar;
        Notifications &notifications;
        // The session's, which outlives every desktop.
        ClipboardHistory &clipboard;
        // Asks Files for its desktop surface, true on creation and false on
        // destruction. Null where Files shows it unasked.
        std::function<void(bool)> requestDesktopSurface;
        // Registers org.tilanux.Dock and org.tilanux.Launchpad for its
        // lifetime.
        bool publish = false;
    };

    DesktopPresentation(Shell &shell, Services services);
    DesktopPresentation(const DesktopPresentation &) = delete;
    DesktopPresentation &operator=(const DesktopPresentation &) = delete;
    ~DesktopPresentation();

    // The Dock and a Files desktop surface are mapped and the wallpaper is
    // ready. Without requestDesktopSurface no Files surface is awaited.
    bool isReady() const;
    base::Signal<> readinessChanged;

    std::optional<CaptureDock> captureDock() const;
    void toggleLaunchpad();
    void toggleClipboard();
    void focusNotification();

private:
    void checkReadiness();

    Shell &m_shell;
    Wallpaper &m_wallpaper;
    MenuBarWindow &m_bar;
    std::function<void(bool)> m_requestDesktopSurface;
    std::unique_ptr<DockWindow> m_dock;
    std::unique_ptr<LaunchpadWindow> m_launchpad;
    std::unique_ptr<ClipboardPicker> m_clipboard;
    std::unique_ptr<NotificationUi> m_notifications;
    bool m_ready = false;
    std::vector<base::Subscription> m_subscriptions;
    base::WeakPtrFactory<DesktopPresentation> m_weak {this};
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_DESKTOP_DESKTOP_PRESENTATION_H_
