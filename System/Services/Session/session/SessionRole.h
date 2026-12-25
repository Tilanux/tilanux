// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#ifndef TILANUX_SESSION_SESSION_ROLE_H
#define TILANUX_SESSION_SESSION_ROLE_H

#include <optional>
#include <string_view>

// How the session manager was started, mirroring the compositor's roles.
// Only the Installation role keeps the session from ending mid-install; the
// Desktop, Login and Setup roles end normally. Behaviour follows the role the
// process was given, never the filesystem.
enum class SessionRole {
    Desktop,
    Login,
    Installation,
    Setup,
};

inline std::optional<SessionRole> parseSessionRole(std::string_view name)
{
    if (name == "desktop")
        return SessionRole::Desktop;
    if (name == "login")
        return SessionRole::Login;
    if (name == "installation")
        return SessionRole::Installation;
    if (name == "setup")
        return SessionRole::Setup;
    return std::nullopt;
}

#endif // TILANUX_SESSION_SESSION_ROLE_H
