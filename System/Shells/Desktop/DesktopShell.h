// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <memory>
#include "Shells/ScreenCapture/ScreenCapture.h"

namespace tilanux::shell {

class ClipboardPicker;
class DockWindow;
class LaunchpadWindow;
class MenuBarWindow;
class Notifications;
class NotificationUi;
class Wallpaper;

class DesktopShell
{
public:
    DesktopShell(Shell &shell, Wallpaper &wallpaper, MenuBarWindow &bar, Notifications &notifications, bool publish);
    ~DesktopShell();

    std::optional<CaptureDock> captureDock() const;
    void toggleLaunchpad();
    void toggleClipboard();
    void focusNotification();

private:
    MenuBarWindow &m_bar;
    std::unique_ptr<DockWindow> m_dock;
    std::unique_ptr<LaunchpadWindow> m_launchpad;
    std::unique_ptr<ClipboardPicker> m_clipboard;
    std::unique_ptr<NotificationUi> m_notifications;
};

} // namespace tilanux::shell
