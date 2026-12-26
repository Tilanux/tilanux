// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "TargetMounts.h"

#include "InstallationCommands.h"

#include "contracts/PartitionPlan.h"

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

TargetMounts::TargetMounts(InstallationCommands& commands)
    : m_commands(commands)
{
}

TargetMounts::~TargetMounts()
{
    if (!m_mountPoints.empty())
        unmountAll();
}

bool TargetMounts::mount(std::vector<std::string> arguments, const std::string& mountPoint)
{
    arguments.insert(arguments.begin(), "mount");
    arguments.push_back(mountPoint);
    if (!m_commands.exec(arguments))
        return false;
    m_mountPoints.push_back(mountPoint);
    return true;
}

bool TargetMounts::unmountLast()
{
    if (m_mountPoints.empty())
        return m_commands.fail("Nothing is mounted to unmount.");
    if (!m_commands.exec({"umount", m_mountPoints.back()}))
        return false;
    m_mountPoints.pop_back();
    return true;
}

bool TargetMounts::mountPartitions(const std::vector<TargetPartition>& partitions)
{
    std::error_code error;
    fs::create_directories(m_commands.target(), error);
    const std::vector<TargetFileSystem> fileSystems = targetFileSystems(partitions);
    std::vector<std::string> mountPoints;
    for (const TargetFileSystem& fileSystem : fileSystems)
        mountPoints.push_back(fileSystem.mountPoint);
    for (const size_t index : mountOrder(mountPoints)) {
        const TargetFileSystem& fileSystem = fileSystems[index];
        if (fileSystem.mountPoint == installer::kMountSwap)
            continue;
        const std::string mountPoint
                = fileSystem.mountPoint == "/" ? m_commands.target() : m_commands.inTarget(fileSystem.mountPoint);
        fs::create_directories(mountPoint, error);
        if (!mount(mountArguments(fileSystem), mountPoint))
            return false;
    }
    return true;
}

std::vector<TargetFileSystem> targetFileSystems(const std::vector<TargetPartition>& partitions)
{
    std::vector<TargetFileSystem> fileSystems;
    for (const TargetPartition& partition : partitions) {
        if (partition.subvolumes.empty()) {
            fileSystems.push_back({partition.device, partition.mountPoint, partition.fsType, {}});
            continue;
        }
        for (const installer::BtrfsSubvolume& subvolume : partition.subvolumes)
            fileSystems.push_back({partition.device, subvolume.mountPoint, partition.fsType, subvolume.name});
    }
    return fileSystems;
}

std::vector<std::string> mountArguments(const TargetFileSystem& fileSystem)
{
    if (fileSystem.subvolume.empty())
        return {fileSystem.device};
    return {"-t", fileSystem.fsType, "-o", "subvol=" + fileSystem.subvolume, fileSystem.device};
}

bool TargetMounts::mountChrootFileSystems(bool efiVariables)
{
    std::error_code error;
    fs::create_directories(m_commands.inTarget("/run/udev"), error);
    if (!mount({"-t", "proc", "proc"}, m_commands.inTarget("/proc"))
        || !mount({"-t", "sysfs", "sysfs"}, m_commands.inTarget("/sys"))
        || !mount({"--bind", "/dev"}, m_commands.inTarget("/dev"))
        || !mount({"--bind", "/dev/pts"}, m_commands.inTarget("/dev/pts"))
        || !mount({"-t", "tmpfs", "tmpfs"}, m_commands.inTarget("/run")))
        return false;
    fs::create_directories(m_commands.inTarget("/run/udev"), error);
    if (!mount({"--bind", "/run/udev"}, m_commands.inTarget("/run/udev")))
        return false;
    // Without it the boot loader's packages cannot add a boot entry; left out
    // when no entry is wanted, so that nothing can.
    if (efiVariables && fs::exists("/sys/firmware/efi/efivars")
        && !mount({"-t", "efivarfs", "efivarfs"}, m_commands.inTarget("/sys/firmware/efi/efivars")))
        return false;
    return true;
}

bool TargetMounts::unmountAll()
{
    bool released = true;
    for (auto it = m_mountPoints.rbegin(); it != m_mountPoints.rend(); ++it) {
        if (m_commands.exec({"umount", *it}))
            continue;
        // Detached so that the next mounts can go, but a file system still in
        // use is not unmounted: an installation cannot succeed with it.
        const std::string busy = m_commands.error();
        m_commands.exec({"umount", "--lazy", *it});
        m_commands.fail("Cannot unmount " + *it + ": " + busy);
        released = false;
    }
    m_mountPoints.clear();
    return released;
}

std::vector<size_t> mountOrder(const std::vector<std::string>& mountPoints)
{
    const auto depth = [&mountPoints](size_t index) {
        const std::string& mountPoint = mountPoints[index];
        if (mountPoint == installer::kMountSwap)
            return size_t(1000);
        return mountPoint == "/" ? size_t(0) : size_t(std::count(mountPoint.begin(), mountPoint.end(), '/'));
    };
    std::vector<size_t> order(mountPoints.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&depth](size_t a, size_t b) { return depth(a) < depth(b); });
    return order;
}
