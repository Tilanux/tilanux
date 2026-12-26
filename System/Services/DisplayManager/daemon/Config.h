// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

#include "SetupState.h"

namespace dm {

struct Config {
    // Separate VTs keep a session's end off the screen; VT1 has the boot splash.
    int greeterVt = 1;
    int sessionVt = 2;
    std::string greeterUser = "tilanux-greeter";
    std::vector<std::string> greeterCommand = {"/usr/bin/tilanux-compositor", "--login"};
    std::string greeterService = "tilanux-dm-greeter";
    std::string sessionService = "tilanux-dm";
    std::vector<std::string> sessionDirectories = {"/usr/local/share/wayland-sessions", "/usr/share/wayland-sessions"};
    std::string defaultSession = "tilanux-wayland";
    // Logged in without a password once per boot, to `autologinSession` or the
    // default; nobody when empty.
    std::string autologinUser;
    std::string autologinSession;
    // The automatic login again whenever its session ends, rather than the
    // login screen; for the live medium, whose user knows no password.
    bool autologinRelogin = false;
    // While the root-owned setup state exists, the setup session takes the
    // login screen's place: it runs as `setupUser` through `setupService`, on
    // the login screen's VT, and automatic login is ignored. The command is
    // the daemon's own, like the login screen's, and never a wayland-sessions
    // entry, which the login screen would offer to every user. None of the
    // setup fields is read from the configuration file: the state path is the
    // contract with the setup-state tooling, and only tests set them.
    std::string setupUser = "tilanux-setup";
    std::vector<std::string> setupCommand = {"/usr/bin/tilanux-wayland-session", "--role", "setup"};
    std::string setupService = "tilanux-dm-setup";
    std::string setupStatePath = tilanux::setup::kDefaultSetupStatePath;
    // The account databases CompleteSetup reads for a usable regular account;
    // the system's own outside tests.
    std::string passwdPath = "/etc/passwd";
    std::string shadowPath = "/etc/shadow";
    std::string shellsPath = "/etc/shells";
    std::string statePath = "/var/lib/tilanux-dm/state.conf";
    std::string backgroundDirectory = "/var/lib/tilanux-dm/backgrounds";
    std::string runtimeDirectory = "/run/tilanux-dm";

    // Defaults, overridden by whatever `path` sets.
    static Config load(const std::string &path = "/etc/tilanux-dm.conf");
};

// Splits a command line at white space; double quotes group, and three in a
// row stand for a quote character.
std::vector<std::string> splitCommand(const std::string &command);

} // namespace dm
