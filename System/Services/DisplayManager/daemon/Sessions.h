// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SetupState.h"

namespace dm {

// One entry of wayland-sessions, as sddm and GDM offer it.
struct SessionEntry {
    // The file name without ".desktop", e.g. "tilanux-wayland".
    std::string id;
    std::string name;
    std::vector<std::string> exec;
    std::vector<std::string> desktopNames;
};

// Hidden, NoDisplay, a missing TryExec or no Exec: not a session.
std::optional<SessionEntry> readSessionFile(const std::string &path);

// An id in an earlier directory hides the same id in later ones.
std::vector<SessionEntry> findSessions(const std::vector<std::string> &directories);

std::optional<SessionEntry> findSession(const std::vector<std::string> &directories, const std::string &id);

// For pam_systemd, set before pam_open_session (sddm's Display::startAuth).
std::vector<std::string> sessionEnvironment(const SessionEntry &session, int vt);
std::vector<std::string> greeterEnvironment(int vt, const std::string &socket);
// The setup session's: a user-class session, so Polkit sees a local, active
// subject, that hands its one login over through the greeter socket. It also
// carries the installer's preselection hints, which only root can read from
// the setup state, to the Setup Assistant running as the setup user.
std::vector<std::string> setupEnvironment(int vt, const std::string &socket, const tilanux::setup::SetupHints &hints);

} // namespace dm
