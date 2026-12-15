// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Notifications.h"

namespace tilanux::system {

Notifications::Notifications(base::dbus::Connection* session)
    : m_service(session, "org.freedesktop.Notifications", "/org/freedesktop/Notifications",
                "org.freedesktop.Notifications")
{
}

void Notifications::post(const std::string& desktopEntry, const std::string& icon,
                         const std::string& title, const std::string& body, int timeoutMs,
                         std::function<void(uint32_t)> delivered)
{
    if (!m_service.isValid()) {
        if (delivered)
            delivered(0);
        return;
    }
    const base::dbus::VariantMap hints{{"desktop-entry", base::dbus::Variant(desktopEntry)}};
    m_calls.track([&](std::function<void()> finished) {
        return m_service.callAsync("Notify", [finished, delivered](const base::dbus::Reply& reply) {
            const auto id = reply.value<uint32_t>().value_or(0);
            finished();
            if (delivered)
                delivered(id);
        }, desktopEntry, uint32_t(0), icon, title, body, std::vector<std::string>{}, hints, int32_t(timeoutMs));
    });
}

} // namespace tilanux::system
