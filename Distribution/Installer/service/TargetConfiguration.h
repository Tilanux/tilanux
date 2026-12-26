// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "PartitionCreation.h"

#include "contracts/PartitionPlan.h"

#include <string>
#include <vector>

namespace installer {
struct Options;
}

class InstallationCommands;

// Initialises the extracted system as a machine of its own: an fstab of its
// file systems, a new machine ID, first-boot setup marked pending through its
// own Setup Assistant tooling, and recovery protection configured through its
// own Recovery component, which must agree with `recoveryObstacle`, the
// reviewed plan's classification (10.1-10.4, 11.9). Nothing of the
// installation environment is written into it: no network connection,
// locale, keyboard layout, time zone or host name (8.4). The target's file
// systems and TargetMounts::mountChrootFileSystems() must be mounted.
bool configureTarget(InstallationCommands& commands, const installer::Options& options,
                     const std::vector<TargetPartition>& partitions, installer::RecoveryObstacle recoveryObstacle);

// One file system the installed system mounts, or swaps to.
struct FileSystemMount
{
    std::string uuid;
    // A directory, or installer::kMountSwap.
    std::string mountPoint;
    std::string fsType;
    // The Btrfs subvolume mounted by name; empty for a whole file system.
    std::string subvolume;
};

// The mounts by UUID, the root first, each Btrfs subvolume by name.
std::string fstab(const std::vector<FileSystemMount>& mounts);

// The target's own programs that the installer runs in it.
inline constexpr char kSetupStateTool[] = "/usr/bin/tilanux-setup-state";
inline constexpr char kRecoveryTool[] = "/usr/bin/tilanux-recovery";

// tilanux-setup-state's command line marking first-boot setup pending, with
// the request's language and keyboard as hints. The request handler has
// validated both (isValidLocale, isValidKeyboardLayout).
std::vector<std::string> setupStateCommand(const installer::Options& options);

// What "tilanux-recovery enable" exits with: protection enabled, or the
// layout found unsupported and that recorded. Any other status is a failure.
inline constexpr int kRecoveryEnabled = 0;
inline constexpr int kRecoveryUnavailable = 3;

// The target's recovery protection against the reviewed plan's.
enum class RecoveryOutcome {
    // Enabled on a plan that supports it.
    Protected,
    // Recorded unavailable on a plan that does not support it.
    Unavailable,
    // The plan supports it; the target's own layout check does not.
    UnexpectedlyUnavailable,
    // The plan does not support it; the target's own layout check enabled it.
    UnexpectedlyProtected,
    // The recovery command failed.
    Failed,
};

RecoveryOutcome recoveryOutcome(installer::RecoveryObstacle obstacle, int enableExitStatus);
