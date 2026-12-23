// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/notification/NotificationUI.h"

#include "Shells/notification/NotificationCentre.h"
#include "Shells/notification/NotificationPopups.h"
#include "Shells/notification/Notifications.h"
#include "Shells/ShellWindow.h"

namespace tilanux::shell {

NotificationUi::NotificationUi(Shell *shell, Notifications &notifications)
    : m_popups(std::make_unique<NotificationPopups>(shell, notifications.banners()))
    , m_centre(std::make_unique<NotificationCentre>(shell, notifications.history(), notifications.banners()))
{
    m_openChanged = m_centre->openChanged.connect([this] { panelsChanged(); });
}

NotificationUi::~NotificationUi()
{
    m_openChanged.reset();
    m_centre.reset();
    m_popups.reset();
}

bool NotificationUi::hasPanel(Panel panel) const
{
    return panel == Panel::NotificationCenter;
}

void NotificationUi::openPanel(Panel panel, ShellWindow *bar, const base::Rect &anchor)
{
    if (panel != Panel::NotificationCenter || !bar)
        return;
    m_centre->open(bar, base::Point(bar->geometry().x() + anchor.x() + 3, bar->geometry().bottom()));
}

void NotificationUi::closePanels()
{
    m_centre->close();
}

bool NotificationUi::isOpen(Panel panel) const
{
    return panel == Panel::NotificationCenter && m_centre->isOpen();
}

} // namespace tilanux::shell
