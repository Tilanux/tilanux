// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "DestinationDiscovery.h"

#include "InstallationClient.h"

#include <algorithm>
#include <utility>

DestinationDiscovery::DestinationDiscovery(InstallationClient& client)
    : m_client(client)
{
}

void DestinationDiscovery::listDisks(DisksLoaded done)
{
    m_client.loadDisks([weak = m_weak.getWeakPtr(), request = ++m_request, done = std::move(done)](
                               std::vector<DiskInfo> disks, std::string error) {
        if (weak && request == weak->m_request)
            done(std::move(disks), std::move(error));
    });
}

void DestinationDiscovery::loadLayout(const DiskInfo& disk, LayoutLoaded done)
{
    m_client.loadLayout(disk.path, [weak = m_weak.getWeakPtr(), request = ++m_request, done = std::move(done)](
                                           installer::DiskLayout layout, std::vector<std::string> fileSystems,
                                           std::string error) {
        if (weak && request == weak->m_request)
            done(std::move(layout), std::move(fileSystems), std::move(error));
    });
}

bool DestinationDiscovery::offers(const std::vector<DiskInfo>& disks, const DiskInfo& disk)
{
    return std::find(disks.begin(), disks.end(), disk) != disks.end();
}

bool DestinationDiscovery::describes(const installer::DiskLayout& layout, const DiskInfo& disk)
{
    return layout.disk == disk.path && layout.snapshot == disk.snapshot && layout.size == disk.size;
}

bool DestinationDiscovery::keepsDraft(const std::vector<DiskInfo>& disks, const installer::DiskLayout& draft)
{
    return draft.disk.empty() || std::any_of(disks.begin(), disks.end(), [&draft](const DiskInfo& disk) {
               return disk.path == draft.disk && disk.snapshot == draft.snapshot;
           });
}
