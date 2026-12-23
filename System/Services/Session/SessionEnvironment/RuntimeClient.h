// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

#include "SessionEnvironment/Environment.h"

// The session's application runtime, org.tilanux.AppRuntime, as the other
// core processes use it. Shutdown calls block for at most five seconds.
namespace tilanux::core::runtime {

// The environment shared by the runtime and the session autostart fallback.
// this process's environment without its Wayland connection or activation
// token, with the user's languages and proxy.
Environment applicationEnvironment(const std::string& activationToken = {});

void launchAutostart(const std::vector<std::string>& command);

bool quitApplication(const std::string& appId);
bool quitAll();
std::vector<std::string> runningApplications();

} // namespace tilanux::core::runtime
