// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationExecution.h"

#include "BootloaderInstallation.h"
#include "LivePackageRemoval.h"
#include "PartitionCreation.h"
#include "TargetConfiguration.h"
#include "DiskLayoutReading.h"
#include "TargetPreparation.h"

#include "base/EventLoop.h"
#include "base/Strings.h"

#include <ctime>
#include <exception>
#include <filesystem>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

// How much of the whole each stage has done when it ends.
static constexpr double kPrepared = 0.04;
static constexpr double kCopied = 0.70;
static constexpr double kConfigured = 0.82;
static constexpr double kBootable = 0.92;

InstallationExecution::InstallationExecution(Paths paths, installer::Options options, installer::PartitionPlan plan)
    : m_paths(std::move(paths))
    , m_options(std::move(options))
    , m_plan(std::move(plan))
    , m_commands(m_paths.target, m_paths.log, m_options.disk, m_plan.layout().sequence)
    , m_mounts(m_commands)
{
}

std::string InstallationExecution::run()
{
    m_commands.openLog();
    const std::time_t now = std::time(nullptr);
    m_commands.log("Installing on " + m_options.disk + " at " + std::string(std::ctime(&now)));

    bool installed = false;
    try {
        installed = install();
    } catch (const std::exception& exception) {
        // Reported like any failed stage; the mounts are still released below.
        m_commands.fail(std::string("The installation stopped unexpectedly: ") + exception.what());
    }
    const std::string failure = m_commands.error();
    const bool unmounted = m_mounts.unmountAll();
    if (!installed && !failure.empty())
        m_commands.fail(failure);
    if (installed && unmounted) {
        m_commands.log("Installed.\n");
        progress(installer::kStageFinish, 1);
        return {};
    }
    if (m_commands.error().empty())
        m_commands.fail("Installation did not finish. Check the installation log.");
    // The state of the disk first: the installer shows a few lines only.
    const std::string report = partialState() + "\n\n" + m_commands.error();
    m_commands.log("Failed: " + report + '\n');
    return report;
}

bool InstallationExecution::install()
{
    const bool uefi = fs::exists("/sys/firmware/efi");

    progress(installer::kStagePrepare, 0);
    // The static image of the medium, never the live system's writable
    // overlay: nothing the live session changed reaches the installed system.
    if (!fs::exists(m_paths.squashfs))
        return m_commands.fail("The live system image " + m_paths.squashfs + " is missing.");
    // Swap and file systems the live session uses on the disk; releasing them
    // changes nothing on it.
    if (!releaseDestination(m_commands, m_options.disk) || !confirmDestination())
        return false;
    m_destinationWritten = true;
    const std::optional<std::vector<TargetPartition>> partitions
            = createPartitions(m_commands, m_options.disk, m_plan);
    if (!partitions || !formatPartitions(m_commands, *partitions) || !m_mounts.mountPartitions(*partitions))
        return false;

    // The live image, extracted onto the mounted partitions.
    progress(installer::kStageCopy, kPrepared);
    const auto copied = [this](std::string_view line) {
        if (const std::optional<double> fraction = unsquashfsProgress(line))
            progress(installer::kStageCopy, kPrepared + (kCopied - kPrepared) * *fraction);
    };
    if (!m_commands.exec({"unsquashfs", "-f", "-percentage", "-d", m_paths.target, m_paths.squashfs}, {}, copied))
        return false;

    progress(installer::kStageConfigure, kCopied);
    // The installer creates no account: personalisation and the first account
    // are the Setup Assistant's, in the installed system.
    if (!m_mounts.mountChrootFileSystems(uefi && m_paths.nvram) || !configureTarget(m_commands, m_options, *partitions)
        || !removeLivePackages(m_commands))
        return false;

    progress(installer::kStageBootloader, kConfigured);
    const BootloaderTarget bootloader {
            .uefi = uefi,
            .freshEsp = formatsEfiSystemPartition(*partitions),
            .nvram = m_paths.nvram,
            .disk = m_options.disk,
            .medium = m_paths.medium,
    };
    if (!installBootloader(m_commands, m_mounts, bootloader))
        return false;

    // The initramfs made again for the installed system's own configuration.
    progress(installer::kStageFinish, kBootable);
    if (!m_commands.chroot({"update-initramfs", "-u", "-k", "all"}))
        return false;
    return m_commands.copyLogToTarget() && m_commands.exec({"sync"});
}

bool InstallationExecution::confirmDestination()
{
    // readLayout runs lsblk and sfdisk as Processes, which need an event loop
    // of this thread.
    tilanux::base::EventLoop loop;
    const std::optional<installer::DiskLayout> layout = readLayout(m_options.disk);
    const installer::DiskLayout& planned = m_plan.layout();
    if (!layout || planned.snapshot.empty() || layout->sequence != planned.sequence || layout->size != planned.size
        || layout->snapshot != planned.snapshot)
        return m_commands.fail("The destination disk or its partitions changed after they were reviewed. "
                               "Select the destination again.");
    m_commands.log("The destination is as it was reviewed.\n");
    return true;
}

static const char* stageDescription(std::string_view stage)
{
    if (stage == installer::kStageCopy)
        return "copying the system";
    if (stage == installer::kStageConfigure)
        return "setting up the system";
    if (stage == installer::kStageBootloader)
        return "installing the boot loader";
    if (stage == installer::kStageFinish)
        return "finishing the installation";
    return "preparing the disk";
}

std::string InstallationExecution::partialState() const
{
    const std::string stopped = std::string("The installation stopped while ") + stageDescription(m_stage) + ". ";
    if (!m_destinationWritten)
        return stopped + "Nothing on " + m_options.disk + " was changed.";
    return stopped + "Partitions on " + m_options.disk
            + " that were to be created, formatted or deleted may already have been, and nothing was undone; "
              "the disk may not start. Partitions that were to be kept were not formatted.";
}

void InstallationExecution::progress(const char* stage, double fraction)
{
    m_stage = stage;
    if (onProgress)
        onProgress(stage, fraction);
}

std::optional<double> unsquashfsProgress(std::string_view line)
{
    const std::optional<int> percent = strings::toNumber<int>(strings::trimmed(line));
    if (!percent || *percent < 0 || *percent > 100)
        return std::nullopt;
    return *percent / 100.0;
}
