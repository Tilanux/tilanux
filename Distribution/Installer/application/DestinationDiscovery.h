// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include "base/WeakPtr.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class InstallationClient;

// A disk the installation service offers to install on.
struct DiskInfo
{
    std::string path;
    std::string model;
    uint64_t size = 0;
    bool removable = false;
    std::string snapshot;

    bool operator==(const DiskInfo&) const = default;
    bool automatic() const { return !snapshot.empty() && size >= installer::kMinimumDiskSize; }
};

// The destinations the installation service offers, and the layout of the one
// chosen. Only the latest request is answered: a new request, or cancel(),
// drops the answers still to come, so that a step never shows the disks or
// partitions asked for by another.
class DestinationDiscovery
{
public:
    using DisksLoaded = std::function<void(std::vector<DiskInfo> disks, std::string error)>;
    using LayoutLoaded = std::function<void(installer::DiskLayout layout, std::vector<std::string> fileSystems,
                                            std::string error)>;

    explicit DestinationDiscovery(InstallationClient& client);

    DestinationDiscovery(const DestinationDiscovery&) = delete;
    DestinationDiscovery& operator=(const DestinationDiscovery&) = delete;

    // The disks, or the error that kept them back.
    void listDisks(DisksLoaded done);
    // The disk's partitions, read again each time, and the file systems that
    // can be made; or the error that kept them back.
    void loadLayout(const DiskInfo& disk, LayoutLoaded done);
    void cancel() { ++m_request; }

    // The disk is still offered as it was chosen.
    static bool offers(const std::vector<DiskInfo>& disks, const DiskInfo& disk);
    // The layout was read from the disk as it was chosen.
    static bool describes(const installer::DiskLayout& layout, const DiskInfo& disk);
    // Partitions drafted on `draft` still apply to one of the disks: none
    // were drafted, or that disk is offered unchanged.
    static bool keepsDraft(const std::vector<DiskInfo>& disks, const installer::DiskLayout& draft);

private:
    InstallationClient& m_client;
    uint64_t m_request = 0;
    tilanux::base::WeakPtrFactory<DestinationDiscovery> m_weak {this};
};
