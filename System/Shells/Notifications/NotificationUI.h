// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_NOTIFICATION_NOTIFICATION_UI_H_
#define TILANUX_SHELL_NOTIFICATION_NOTIFICATION_UI_H_

#include <memory>

#include "base/Signal.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Menus/MenuBarPanels.h"

namespace tilanux::shell {

class NotificationCentre;
class NotificationPopups;
class Notifications;

class NotificationUi : public Component, public MenuBarPanels
{
public:
    NotificationUi(Shell *shell, Notifications &notifications);
    ~NotificationUi() override;

    NotificationPopups &popups() const { return *m_popups; }
    NotificationCentre &centre() const { return *m_centre; }

    bool hasPanel(Panel panel) const override;
    void openPanel(Panel panel, ShellWindow *bar, const base::Rect &anchor) override;
    void closePanels() override;
    bool isOpen(Panel panel) const override;

private:
    std::unique_ptr<NotificationPopups> m_popups;
    std::unique_ptr<NotificationCentre> m_centre;
    base::Subscription m_openChanged;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_NOTIFICATION_NOTIFICATION_UI_H_
