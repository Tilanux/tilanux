// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "TargetConfiguration.h"

#include "InstallationCommands.h"
#include "TargetMounts.h"

#include "contracts/InstallationRequest.h"

#include "base/Strings.h"

#include <filesystem>
#include <map>
#include <optional>
#include <unistd.h>

namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

// The file systems exactly as the target is mounted from them, so that the
// installed system mounts what was installed: each by UUID, a Btrfs
// subvolume by name.
static bool writeFstab(InstallationCommands& commands, const std::vector<TargetPartition>& partitions)
{
    std::map<std::string, std::string> uuids;
    std::vector<FileSystemMount> mounts;
    for (const TargetFileSystem& fileSystem : targetFileSystems(partitions)) {
        auto [found, added] = uuids.try_emplace(fileSystem.device);
        if (added)
            found->second = commands.uuidOf(fileSystem.device);
        if (found->second.empty())
            return commands.fail("The file system on " + fileSystem.device + " has no UUID.");
        mounts.push_back({found->second, fileSystem.mountPoint, fileSystem.fsType, fileSystem.subvolume});
    }
    return commands.writeFile(commands.inTarget("/etc/fstab"), fstab(mounts));
}

// The payload carries no machine ID, and any it has is removed first, so the
// target's own systemd-machine-id-setup makes a new one and keeps nothing.
static bool makeMachineIdentity(InstallationCommands& commands)
{
    for (const char* path : {"/etc/machine-id", "/var/lib/dbus/machine-id"}) {
        std::error_code error;
        fs::remove(commands.inTarget(path), error);
        if (error)
            return commands.fail(std::string("Cannot remove ") + path + " from the installed system: " + error.message());
    }
    if (!commands.chroot({"systemd-machine-id-setup"}))
        return false;
    if (fs::is_directory(commands.inTarget("/var/lib/dbus"))) {
        std::error_code error;
        fs::create_symlink("/etc/machine-id", commands.inTarget("/var/lib/dbus/machine-id"), error);
        if (error)
            return commands.fail("Cannot link /var/lib/dbus/machine-id in the installed system: " + error.message());
    }
    return true;
}

// A program of the target's own components that the installer must run; its
// absence is a defect of the system payload, not a step to leave out.
static bool requireTargetProgram(InstallationCommands& commands, const char* program)
{
    if (::access(commands.inTarget(program).c_str(), X_OK) == 0)
        return true;
    return commands.fail(std::string("The system to install has no ") + program
                         + "; the installation medium is defective. Use another installation medium.");
}

// The setup state is written by the target's own Setup Assistant tooling, the
// only writer it has; the installer never writes the file itself (10.3).
static bool markSetupPending(InstallationCommands& commands, const installer::Options& options)
{
    return requireTargetProgram(commands, kSetupStateTool) && commands.chroot(setupStateCommand(options));
}

// The target's own Recovery component classifies the target's mounted layout
// from inside it: in a chroot, /proc/self/mountinfo lists only the mounts
// below the root directory, relative to it. Its result must be the plan's.
static bool configureRecovery(InstallationCommands& commands, installer::RecoveryObstacle obstacle)
{
    if (!requireTargetProgram(commands, kRecoveryTool))
        return false;
    std::string output;
    const std::optional<int> status = commands.chrootExitStatus({kRecoveryTool, "enable"}, &output);
    if (!status)
        return false;
    const std::string report(strings::trimmed(output));
    switch (recoveryOutcome(obstacle, *status)) {
    case RecoveryOutcome::Protected:
    case RecoveryOutcome::Unavailable:
        return true;
    case RecoveryOutcome::UnexpectedlyUnavailable:
        return commands.fail("The reviewed partitions support system snapshots, but the installed system's recovery "
                             "check finds its layout unsupported:\n" + report);
    case RecoveryOutcome::UnexpectedlyProtected:
        return commands.fail("The reviewed partitions do not support system snapshots, but the installed system's "
                             "recovery check enabled them:\n" + report);
    case RecoveryOutcome::Failed:
        break;
    }
    return commands.fail(std::string(kRecoveryTool) + " enable failed with exit code " + std::to_string(*status)
                         + (report.empty() ? std::string() : ":\n" + report));
}

bool configureTarget(InstallationCommands& commands, const installer::Options& options,
                     const std::vector<TargetPartition>& partitions, installer::RecoveryObstacle recoveryObstacle)
{
    return writeFstab(commands, partitions) && makeMachineIdentity(commands) && markSetupPending(commands, options)
            && configureRecovery(commands, recoveryObstacle);
}

std::string fstab(const std::vector<FileSystemMount>& mounts)
{
    std::string text = "# <file system> <mount point> <type> <options> <dump> <pass>\n";
    std::vector<std::string> mountPoints;
    for (const FileSystemMount& mount : mounts)
        mountPoints.push_back(mount.mountPoint);
    for (const size_t index : mountOrder(mountPoints)) {
        const FileSystemMount& mount = mounts[index];
        const std::string device = "UUID=" + mount.uuid;
        if (mount.mountPoint == installer::kMountSwap) {
            text += device + " none swap sw 0 0\n";
        } else if (mount.fsType == "vfat") {
            text += device + ' ' + mount.mountPoint + " vfat umask=0077 0 1\n";
        } else {
            std::string fsOptions = "defaults,noatime";
            if (!mount.subvolume.empty())
                fsOptions += ",subvol=" + mount.subvolume;
            // fsck checks ext4 only: the root first, the rest after it. Btrfs
            // and XFS check themselves when mounted.
            const char* pass = mount.fsType != "ext4" ? "0" : mount.mountPoint == "/" ? "1" : "2";
            text += device + ' ' + mount.mountPoint + ' ' + mount.fsType + ' ' + fsOptions + " 0 " + pass + '\n';
        }
    }
    return text;
}

std::vector<std::string> setupStateCommand(const installer::Options& options)
{
    std::vector<std::string> command {kSetupStateTool, "set-pending"};
    if (!options.languageHint.empty())
        command.insert(command.end(), {"--language", options.languageHint});
    if (!options.keyboardHint.empty())
        command.insert(command.end(), {"--keyboard", options.keyboardHint});
    return command;
}

RecoveryOutcome recoveryOutcome(installer::RecoveryObstacle obstacle, int enableExitStatus)
{
    const bool capable = obstacle == installer::RecoveryObstacle::None;
    if (enableExitStatus == kRecoveryEnabled)
        return capable ? RecoveryOutcome::Protected : RecoveryOutcome::UnexpectedlyProtected;
    if (enableExitStatus == kRecoveryUnavailable)
        return capable ? RecoveryOutcome::UnexpectedlyUnavailable : RecoveryOutcome::Unavailable;
    return RecoveryOutcome::Failed;
}
