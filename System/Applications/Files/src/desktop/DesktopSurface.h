// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "core/Common.h"

#include "base/DBus.h"

#include <memory>

namespace tilanux::ui {
class TrustedConnection;
}

namespace fm {

class DesktopWindow;
class FileManagerHost;

// The desktop the session's file manager daemon draws: the trusted shell
// connection the session hands it, the desktop window on it, and, on the
// live medium, when the shell asks for that window.
class DesktopSurface
{
public:
    DesktopSurface(base::dbus::Connection* bus, FileManagerHost& host);
    ~DesktopSurface();
    DesktopSurface(const DesktopSurface&) = delete;
    DesktopSurface& operator=(const DesktopSurface&) = delete;

    // Takes the session's trusted Wayland connection; false when the socket
    // offers no shell interface or a desktop exists already.
    bool connect(int socket);
    // Shows the desktop on the trusted connection: at once on an installed
    // system, and while org.tilanux.LiveShell requests it on the live medium.
    void follow();
    // An ordinary window of the output's size, without a trusted connection.
    void showWindow();

private:
    void show();

    base::dbus::Connection* m_bus;
    FileManagerHost& m_host;
    // Declared in this order so that the request subscriptions go first, then
    // the window, then the connection it lives on.
    std::unique_ptr<ui::TrustedConnection> m_connection;
    std::unique_ptr<DesktopWindow> m_window;
    base::dbus::Match m_requested;
    base::dbus::PendingCall m_query;
};

} // namespace fm
