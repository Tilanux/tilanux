// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBus.h"
#include "ui/Theme.h"

namespace tilanux::ui {

class AppearanceSubscription
{
public:
    AppearanceSubscription(base::dbus::Connection* bus, const std::string& settingsPath);
    AppearanceSubscription(const AppearanceSubscription&) = delete;
    AppearanceSubscription& operator=(const AppearanceSubscription&) = delete;

private:
    void refresh();
    void loadPreferences();

    std::string m_settingsPath;
    base::dbus::Proxy m_service;
    base::dbus::PendingCall m_read;
    base::dbus::Match m_changes;
    base::dbus::NameWatch m_owner;
};

} // namespace tilanux::ui
