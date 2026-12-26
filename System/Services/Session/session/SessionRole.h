// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#ifndef TILANUX_SESSION_SESSION_ROLE_H
#define TILANUX_SESSION_SESSION_ROLE_H

#include <cstdlib>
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

// The name parseSessionRole reads, which is also the compositor's --role value.
inline const char *sessionRoleName(SessionRole role)
{
    switch (role) {
    case SessionRole::Desktop:
        return "desktop";
    case SessionRole::Login:
        return "login";
    case SessionRole::Installation:
        return "installation";
    case SessionRole::Setup:
        return "setup";
    }
    // The switch covers every enumerator. Only a value cast from outside the
    // enumeration reaches here, which is a programming error and never a role;
    // abort rather than start a compositor with a guessed composition.
    std::abort();
}

// The program a role's session exists to host, started once the compositor
// is ready and restarted like the core processes: the Setup Assistant in the
// Setup role. The other roles host none of their own; their applications
// come from autostart.
inline std::optional<std::string_view> sessionRoleProgram(SessionRole role)
{
    if (role == SessionRole::Setup)
        return "tilanux-setup-assistant";
    return std::nullopt;
}

#endif // TILANUX_SESSION_SESSION_ROLE_H
