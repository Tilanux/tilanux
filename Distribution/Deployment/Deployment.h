// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>

namespace tilanux::deployment {
enum class Operation { Initialize, Stage, Health, Offline, Inspect, Previous, Recovery, Rollback, RestoreDefault, Prune };
void execute(Operation operation);
struct Release;
// Caller holds deployment.lock and has mounted all validated roles privately.
void installSystem(const Release &release, const std::string &identity, bool fresh, bool eraseSystem);
void selectStartup(bool previous);
enum class Medium { Offline, Network };
void composeMedium(Medium medium);
} // namespace tilanux::deployment
