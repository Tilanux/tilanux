// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_CORE_COMPOSITOR_OPTIONS_H_
#define TILANUX_CORE_COMPOSITOR_OPTIONS_H_

#include <optional>
#include <string>
#include <vector>

#include "compositor/OutputScale.h"

namespace tilanux::core {

// How the compositor was started decides the shell it builds; no behaviour
// is inferred from the filesystem.
enum class SessionRole { Desktop, Login, Installation, Setup };

// The lock screen, and its unlock password, exist only in the interactive
// installed-system roles. Installation and Setup have no lock screen: their
// sessions run without an account secret anyone at the keyboard knows.
inline bool roleHasLockScreen(SessionRole role)
{
    return role == SessionRole::Desktop || role == SessionRole::Login;
}

struct CompositorOptions {
    // Empty after reporting a validation failure; exits for --help, --version and unknown options.
    static std::optional<CompositorOptions> parse(int argc, char **argv);

    std::string socketName;
    std::string drmDevice;
    bool noDrm = false;
    int headlessOutputs = 1;
    bool wmDemo = false;
    bool wmDemoScript = false;
    std::string shellControlSocket;
    SessionRole role = SessionRole::Desktop;
    // Kept in sync with role (login == role is Login) until --login is removed.
    bool login = false;
    // -1 when the session passed none.
    int readyFd = -1;
    std::vector<std::string> clipboardClients;
    std::vector<std::string> captureClients;
    std::vector<std::string> computerControlClients;
    std::vector<std::string> windowPlacementClients;
    // Empty means the saved selection.
    std::string inputMethodId;
    compositor::OutputScale scale;
    double animationDurationScale = 1;
    std::string displayConfigService;
    bool xwayland = true;
    bool xwaylandSoftware = false;
    std::string xwaylandReadyFile;
    // base::logging rules, e.g. "tilanux.compositor.debug=true".
    std::string logRules;
    // The display manager's greeter socket, from GREETD_SOCK; see
    // takeGreeterSocket(). Empty when the compositor was given none.
    std::string greeterSocket;

    bool demoEnabled() const { return wmDemo || wmDemoScript; }
};

// Reads GREETD_SOCK and removes it from this process's environment, before
// the compositor starts anything: only the compositor's own greeter (the Login
// role) and the Setup role's session handoff talk to the display manager's
// greeter socket, and no program the compositor starts inherits its path.
std::string takeGreeterSocket();
// The screenshot tool and the recorder are not among them: anyone could run them.
std::vector<std::string> captureExecutables(const CompositorOptions &options);

} // namespace tilanux::core

#endif // TILANUX_CORE_COMPOSITOR_OPTIONS_H_
