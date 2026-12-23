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

bool TargetMounts::mountPartitions(const std::vector<TargetPartition>& partitions)
{
    std::error_code error;
    fs::create_directories(m_commands.target(), error);
    std::vector<std::string> mountPoints;
    for (const TargetPartition& partition : partitions)
        mountPoints.push_back(partition.mountPoint);
    for (const size_t index : mountOrder(mountPoints)) {
        const TargetPartition& partition = partitions[index];
        if (partition.mountPoint == installer::kMountSwap)
            continue;
        const std::string mountPoint
                = partition.mountPoint == "/" ? m_commands.target() : m_commands.inTarget(partition.mountPoint);
        fs::create_directories(mountPoint, error);
        if (!mount({partition.device}, mountPoint))
            return false;
    }
    return true;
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
        if (!m_commands.exec({"umount", *it}) && !m_commands.exec({"umount", "--lazy", *it}))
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
