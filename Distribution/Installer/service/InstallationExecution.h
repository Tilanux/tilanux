// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.

#pragma once

#include "InstallationCommands.h"
#include "TargetMounts.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

// Puts the live system on a disk: partitions it as planned, formats and mounts
// the partitions, copies the live image, sets up the user and the machine,
// swaps the live packages for a boot loader and unmounts everything again.
// Runs commands one after the other and blocks, so it belongs on a thread of
// its own.
class InstallationExecution
{
public:
    struct Paths
    {
        std::string squashfs = "/run/live/medium/live/filesystem.squashfs";
        // Where the medium's package pool is.
        std::string medium = "/run/live/medium";
        std::string target = "/run/tilanux-installer/target";
        std::string log = "/var/log/tilanux-installer.log";
        // Off, the firmware's boot entries stay as they are; only the
        // removable media path boots the disk.
        bool nvram = true;
    };

    InstallationExecution(Paths paths, installer::Options options, installer::PartitionPlan plan);

    InstallationExecution(const InstallationExecution&) = delete;
    InstallationExecution& operator=(const InstallationExecution&) = delete;

    // A stage of InstallationRequest.h and the fraction done of the whole.
    std::function<void(const std::string& stage, double fraction)> onProgress;

    // Empty when the system was installed, what went wrong otherwise.
    std::string run();

private:
    // The stages in order; false at the first that fails.
    bool install();
    void progress(const char* stage, double fraction);

    Paths m_paths;
    installer::Options m_options;
    installer::PartitionPlan m_plan;
    InstallationCommands m_commands;
    // Runs its commands through m_commands, so it is declared after it.
    TargetMounts m_mounts;
};

// A percentage line of unsquashfs -percentage, as a fraction.
std::optional<double> unsquashfsProgress(std::string_view line);
