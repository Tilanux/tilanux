// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

namespace tilanux::deployment {
enum class Operation { Initialize, Stage, Health, Offline, Inspect, Previous, Recovery, Rollback, RestoreDefault, Prune };
void execute(Operation operation);
enum class Medium { Offline, Network };
void composeMedium(Medium medium);
} // namespace tilanux::deployment
