// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationExecution.h"

#include "BootloaderInstallation.h"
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
static constexpr double kVerified = 0.06;
static constexpr double kPrepared = 0.09;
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
    // Success only once every stage is done, every target mount is gone and
    // what was written is on the disk (9.9).
    if (installed && unmounted && m_commands.exec({"sync"})) {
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

    // The system payload, checked before anything is done to the destination
    // disk (9.6, 9.7). It stays open from here on, and the extraction reads
    // this descriptor: what is deployed is the file that was verified, even if
    // its path came to name another one. Its content cannot change in between
    // either: on the medium it lies on a read-only ISO 9660 file system.
    progress(installer::kStageVerify, 0);
    tilanux::base::dbus::UnixFd payload;
    if (!openVerifiedPayload(payload))
        return false;

    progress(installer::kStagePrepare, kVerified);
    // Swap and file systems the installation session uses on the disk;
    // releasing them changes nothing on it.
    if (!releaseDestination(m_commands, m_options.disk) || !confirmDestination())
        return false;
    m_destinationWritten = true;
    const std::optional<std::vector<TargetPartition>> partitions
            = createPartitions(m_commands, m_options.disk, m_plan);
    if (!partitions || !formatPartitions(m_commands, m_mounts, *partitions) || !m_mounts.mountPartitions(*partitions))
        return false;

    // The verified payload, extracted onto the mounted partitions; a Btrfs
    // system lands in its subvolumes, not at the top level.
    progress(installer::kStageCopy, kPrepared);
    const auto copied = [this](std::string_view line) {
        if (const std::optional<double> fraction = unsquashfsProgress(line))
            progress(installer::kStageCopy, kPrepared + (kCopied - kPrepared) * *fraction);
    };
    if (!m_commands.execWithFile({"unsquashfs", "-f", "-percentage", "-d", m_paths.target,
                                  InstallationCommands::kInheritedFile},
                                 payload.fd(), copied))
        return false;

    progress(installer::kStageConfigure, kCopied);
    // The payload holds the operating system only, so nothing is removed
    // from the target. The installer creates no account: personalisation and
    // the first account are the Setup Assistant's, in the installed system,
    // which starts in it because the target's setup state is pending.
    if (!m_mounts.mountChrootFileSystems(uefi && m_paths.nvram)
        || !configureTarget(m_commands, m_options, *partitions, m_plan.recoveryObstacle()))
        return false;

    progress(installer::kStageBootloader, kConfigured);
    const BootloaderTarget bootloader {
            .uefi = uefi,
            .freshEsp = formatsEfiSystemPartition(*partitions),
            .nvram = m_paths.nvram,
            .disk = m_options.disk,
            .offlinePool = m_paths.medium + kOfflinePoolOnMedium,
    };
    if (!installBootloader(m_commands, m_mounts, bootloader))
        return false;

    // The initramfs made again by the installed system's own initramfs-tools,
    // for its installed kernel and its own configuration (7.6).
    progress(installer::kStageFinish, kBootable);
    if (!m_commands.chroot({"update-initramfs", "-u", "-k", "all"}))
        return false;
    return m_commands.copyLogToTarget();
}

bool InstallationExecution::openVerifiedPayload(tilanux::base::dbus::UnixFd& payload)
{
    const auto damaged = [this](const std::string& problem) {
        return m_commands.fail("The installation medium is damaged: " + problem
                               + " Use another copy of the installation medium.");
    };
    PayloadManifest manifest;
    if (const std::string problem = readPayloadManifest(m_paths.manifest, manifest); !problem.empty())
        return damaged(problem);
    tilanux::base::dbus::UnixFd file;
    if (const std::string problem = openPayload(m_paths.payload, file); !problem.empty())
        return damaged(problem);
    m_commands.log("Verifying the system payload " + m_paths.payload + " of revision " + manifest.revision + ", "
                   + std::to_string(manifest.bytes) + " bytes, against " + m_paths.manifest + ".\n");
    const auto verified = [this](double fraction) { progress(installer::kStageVerify, kVerified * fraction); };
    if (const std::string problem = verifyPayload(file.fd(), manifest, verified); !problem.empty())
        return damaged(problem);
    m_commands.log("The system payload matches its manifest.\n");
    payload = std::move(file);
    return true;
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
    if (stage == installer::kStageVerify)
        return "checking the installation medium";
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
