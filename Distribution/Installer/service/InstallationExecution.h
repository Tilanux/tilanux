// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.

#pragma once

#include "InstallationCommands.h"
#include "PayloadVerification.h"
#include "TargetMounts.h"

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include "base/DBusTypes.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

// Puts the system on a disk: verifies the medium's system payload against its
// manifest, then partitions the disk as planned, formats and mounts the
// partitions, extracts the payload, makes the target its own machine, installs
// a boot loader and unmounts everything again. The payload is the operating
// system only, so nothing is removed from the target afterwards. It creates no
// account; that is the Setup Assistant's in the installed system. Runs
// commands one after the other and blocks, so it belongs on a thread of its
// own.
class InstallationExecution
{
public:
    static constexpr char kMedium[] = "/run/live/medium";

    struct Paths
    {
        // The installation medium: the system payload, its manifest and the
        // boot loader package pool.
        std::string medium = kMedium;
        // The service's own configuration decides which payload it deploys
        // and the medium's manifest what it must be; nothing of either comes
        // from the request, whose sender is not trusted with it.
        std::string payload = std::string(kMedium) + kPayloadOnMedium;
        std::string manifest = std::string(kMedium) + kManifestOnMedium;
        std::string target = "/run/tilanux-installer/target";
        std::string log = "/var/log/tilanux-installer.log";
        // Exists from the dispatch of an installation until its outcome is
        // known. On tmpfs, so only an installation of this boot leaves it.
        std::string jobRecord = "/run/tilanux-installer/job";
        // Off, the firmware's boot entries stay as they are; only the
        // removable media path boots the disk.
        bool nvram = true;
    };

    InstallationExecution(Paths paths, installer::Options options, installer::PartitionPlan plan);

    InstallationExecution(const InstallationExecution&) = delete;
    InstallationExecution& operator=(const InstallationExecution&) = delete;

    // A stage of InstallationRequest.h and the fraction done of the whole.
    std::function<void(const std::string& stage, double fraction)> onProgress;

    // Empty when the system was installed; otherwise what went wrong, led by
    // the stage it stopped in and whether the destination disk was changed.
    std::string run();

private:
    // The stages in order; false at the first that fails.
    bool install();
    // The payload as the manifest describes it, opened into `payload`; false,
    // reporting a damaged medium, otherwise. Runs no command and writes
    // nothing but the log.
    bool openVerifiedPayload(tilanux::base::dbus::UnixFd& payload);
    // The disk and its partitions still as they were reviewed and planned;
    // checked last before anything is written to the disk.
    bool confirmDestination();
    // What was done to the destination disk by the time the installation
    // stopped. Nothing is undone.
    std::string partialState() const;
    void progress(const char* stage, double fraction);

    Paths m_paths;
    installer::Options m_options;
    installer::PartitionPlan m_plan;
    // The stage running, one of InstallationRequest.h.
    const char* m_stage = installer::kStageVerify;
    // From the first command that writes to the destination disk on.
    bool m_destinationWritten = false;
    InstallationCommands m_commands;
    // Runs its commands through m_commands, so it is declared after it.
    TargetMounts m_mounts;
};

// A percentage line of unsquashfs -percentage, as a fraction.
std::optional<double> unsquashfsProgress(std::string_view line);
