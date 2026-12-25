// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "desktop/DesktopSurface.h"

#include "desktop/DesktopWindow.h"

#include "platform/TrustedConnection.h"

namespace fm {

DesktopSurface::DesktopSurface(FileManagerHost& host)
    : m_host(host)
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
    show();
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
