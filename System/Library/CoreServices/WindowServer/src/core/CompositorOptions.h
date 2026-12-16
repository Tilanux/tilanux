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
    bool login = false;
    bool recovery = false;
    bool desktop() const { return !login && !recovery; }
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

    bool demoEnabled() const { return wmDemo || wmDemoScript; }
};

// The screenshot tool and the recorder are not among them: anyone could run them.
std::vector<std::string> captureExecutables(const CompositorOptions &options);

} // namespace tilanux::core

#endif // TILANUX_CORE_COMPOSITOR_OPTIONS_H_
