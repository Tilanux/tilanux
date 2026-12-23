// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "desktop/DesktopSurface.h"

#include "desktop/DesktopWindow.h"

#include "platform/TrustedConnection.h"

#include <filesystem>

namespace fm {

DesktopSurface::DesktopSurface(base::dbus::Connection* bus, FileManagerHost& host)
    : m_bus(bus)
    , m_host(host)
{
}

DesktopSurface::~DesktopSurface() = default;

bool DesktopSurface::connect(int socket)
{
    auto connection = ui::TrustedConnection::fromFd(socket);
    if (!connection || !connection->hasShell() || m_connection || m_window)
        return false;
    m_connection = std::move(connection);
    return true;
}

void DesktopSurface::follow()
{
    if (!std::filesystem::exists("/run/live/medium")) {
        show();
        return;
    }
    if (!m_bus)
        return;

    // Subscribe before querying so a resident restart cannot miss the switch.
    base::dbus::Proxy shell(m_bus, "org.tilanux.LiveShell", "/LiveShell", "org.tilanux.LiveShell");
    m_requested = shell.onSignal("DesktopRequested", [this](const base::dbus::Message& message) {
        bool requested = false;
        if (!message.read(requested))
            return;
        m_query.reset();
        if (requested)
            show();
        else
            m_window.reset();
    });
    m_query = shell.callAsync("desktopRequested", [this](const base::dbus::Reply& reply) {
        if (reply.value<bool>().value_or(false))
            show();
    });
}

void DesktopSurface::show()
{
    if (m_connection && !m_window)
        m_window = std::make_unique<DesktopWindow>(m_connection.get(), m_host);
}

void DesktopSurface::showWindow()
{
    if (!m_connection && !m_window)
        m_window = std::make_unique<DesktopWindow>(nullptr, m_host);
}

} // namespace fm
