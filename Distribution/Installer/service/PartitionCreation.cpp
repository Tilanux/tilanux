// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "PartitionCreation.h"

#include "DiskLayoutReading.h"
#include "InstallationCommands.h"
#include "StorageDeviceDiscovery.h"
#include "TargetMounts.h"

#include "contracts/PartitionPlan.h"

#include <algorithm>
#include <filesystem>
#include <unistd.h>

namespace fs = std::filesystem;

std::optional<std::vector<TargetPartition>> createPartitions(InstallationCommands& commands, const std::string& disk,
                                                             const installer::PartitionPlan& plan)
{
    const uint64_t sector = plan.layout().sectorSize;
    if (sector == 0) {
        commands.fail("The disk's sector size is unknown.");
        return std::nullopt;
    }
    // Checked before the first write: sfdisk takes whole sectors.
    for (const installer::PlannedPartition& partition : plan.partitions()) {
        if (partition.isNew() && (partition.start % sector || partition.size % sector || partition.size == 0)) {
            commands.fail("A planned partition does not fit the disk's sectors. Review the partitions again.");
            return std::nullopt;
        }
    }
    if (plan.hasNewTable()) {
        if (!commands.exec({"wipefs", "--all", "--force", disk})
            || !commands.exec({"sfdisk", "--wipe", "always", disk}, "label: gpt\n"))
            return std::nullopt;
    }
    if (!plan.deleted().empty()) {
        std::vector<std::string> command {"sfdisk", "--delete", disk};
        for (const int number : plan.deleted())
            command.push_back(std::to_string(number));
        if (!commands.exec(command))
            return std::nullopt;
    }
    for (const installer::PlannedPartition& partition : plan.partitions()) {
        if (!partition.isNew())
            continue;
        const std::string name = plan.table() != "gpt"           ? std::string()
                : partition.mountPoint == "/boot/efi"            ? "EFI"
                : partition.mountPoint == "/"                    ? "Tilanux"
                : partition.mountPoint == installer::kMountBiosBoot ? "BIOS"
                                                                 : std::string();
        const std::string line = newPartition(partition.start / sector, partition.size / sector,
                                              installer::partitionType(partition.mountPoint), name);
        if (!commands.exec({"sfdisk", "--append", "--wipe-partitions", "always", disk}, line))
            return std::nullopt;
    }
    if (!commands.exec({"udevadm", "settle", "--timeout=10"}))
        return std::nullopt;

    // New partitions are numbered by sfdisk; their starts find them again.
    std::string json;
    if (!commands.exec({"sfdisk", "--json", disk}, {}, {}, &json))
        return std::nullopt;
    const std::optional<installer::DiskLayout> written = parseSfdisk(json);
    if (!written || written->disk != disk || written->sectorSize != sector || written->table != plan.table()) {
        commands.fail("The new partition table cannot be read.");
        return std::nullopt;
    }
    std::vector<TargetPartition> partitions;
    for (const installer::PlannedPartition& partition : plan.partitions()) {
        if (partition.mountPoint.empty() || partition.mountPoint == installer::kMountBiosBoot)
            continue;
        std::string device;
        for (const installer::ExistingPartition& existing : written->partitions) {
            if (existing.start == partition.start && existing.size == partition.size
                && (partition.isNew() || existing.path == partition.path)
                && existing.path == partitionPath(disk, existing.number))
                device = existing.path;
        }
        if (device.empty()) {
            commands.fail("A new partition is missing from the partition table.");
            return std::nullopt;
        }
        if (!matchesPartition(disk, device, partition.start, partition.size)) {
            commands.fail("The kernel partition layout differs from the reviewed plan. Check " + device + ".");
            return std::nullopt;
        }
        partitions.push_back({device, partition.mountPoint, partition.fsType, partition.format, partition.subvolumes});
    }
    return partitions;
}

// The subvolumes at the top level of the file system just made on the
// partition. Their names come from the plan, which allows only @ and @home.
static bool createSubvolumes(InstallationCommands& commands, TargetMounts& mounts, const TargetPartition& partition)
{
    if (!partition.format || partition.fsType != "btrfs")
        return commands.fail("Subvolumes were planned on " + partition.device + ", which is not a new Btrfs file system.");
    std::error_code error;
    fs::create_directories(commands.target(), error);
    if (error)
        return commands.fail("Cannot create " + commands.target() + ": " + error.message());
    // subvolid=5 is the top level, whatever the default subvolume.
    if (!mounts.mount({"-t", "btrfs", "-o", "subvolid=5", partition.device}, commands.target()))
        return false;
    for (const installer::BtrfsSubvolume& subvolume : partition.subvolumes) {
        if (!commands.exec({"btrfs", "subvolume", "create", commands.target() + '/' + subvolume.name}))
            return false;
    }
    return mounts.unmountLast();
}

bool formatPartitions(InstallationCommands& commands, TargetMounts& mounts,
                      const std::vector<TargetPartition>& partitions)
{
    for (const TargetPartition& partition : partitions) {
        if (!fs::exists(partition.device))
            return commands.fail("The partition " + partition.device + " did not appear.");
        if (!partition.format)
            continue;
        const std::string label = partition.mountPoint == "/" ? "Tilanux"
                : partition.mountPoint == "/boot/efi"         ? "EFI"
                                                              : "";
        std::vector<std::string> command = mkfsCommand(partition.fsType, label);
        command.push_back(partition.device);
        if (!commands.exec(command))
            return false;
        if (!partition.subvolumes.empty() && !createSubvolumes(commands, mounts, partition))
            return false;
    }
    return true;
}

bool formatsEfiSystemPartition(const std::vector<TargetPartition>& partitions)
{
    return std::any_of(partitions.begin(), partitions.end(), [](const TargetPartition& partition) {
        return partition.format && partition.mountPoint == "/boot/efi";
    });
}

std::string newPartition(uint64_t startSector, uint64_t sizeSectors, const std::string& type, const std::string& name)
{
    std::string line = "start=" + std::to_string(startSector) + ", size=" + std::to_string(sizeSectors) + ", type=" + type;
    if (!name.empty())
        line += ", name=\"" + name + '"';
    return line + '\n';
}

std::vector<std::string> availableFileSystems()
{
    std::vector<std::string> types;
    for (const std::string& type : installer::fileSystems()) {
        const std::string program = mkfsCommand(type, {}).front();
        if (::access(("/usr/sbin/" + program).c_str(), X_OK) == 0 || ::access(("/sbin/" + program).c_str(), X_OK) == 0)
            types.push_back(type);
    }
    return types;
}

std::vector<std::string> mkfsCommand(const std::string& fsType, const std::string& label)
{
    std::vector<std::string> command;
    if (fsType == "ext4")
        command = {"mkfs.ext4", "-F", "-q"};
    else if (fsType == "btrfs")
        command = {"mkfs.btrfs", "-f", "-q"};
    else if (fsType == "xfs")
        command = {"mkfs.xfs", "-f", "-q"};
    else if (fsType == "vfat")
        command = {"mkfs.vfat", "-F", "32"};
    else
        command = {"mkswap"};
    if (!label.empty()) {
        command.push_back(fsType == "vfat" ? "-n" : "-L");
        command.push_back(label);
    }
    return command;
}
