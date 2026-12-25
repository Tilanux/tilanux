// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "core/Common.h"

#include <memory>

namespace tilanux::ui {
class TrustedConnection;
}

namespace fm {

class DesktopWindow;
class FileManagerHost;

// The desktop the session's file manager daemon draws on the trusted shell
// connection the session hands it over the desktop socket. The session's
// Desktop-role shell is what asks for the desktop; no live concept remains.
class DesktopSurface
{
public:
    explicit DesktopSurface(FileManagerHost& host);
    ~DesktopSurface();
    DesktopSurface(const DesktopSurface&) = delete;
    DesktopSurface& operator=(const DesktopSurface&) = delete;

    // Takes the session's trusted Wayland connection; false when the socket
    // offers no shell interface or a desktop exists already.
    bool connect(int socket);
    // Maps the desktop on the trusted connection the session handed over.
    void follow();
    // An ordinary window of the output's size, without a trusted connection.
    void showWindow();

private:
    void show();

    FileManagerHost& m_host;
    // The window lives on the connection, so the connection outlives it.
    std::unique_ptr<ui::TrustedConnection> m_connection;
    std::unique_ptr<DesktopWindow> m_window;
};

} // namespace fm
