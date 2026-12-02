// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "base/signal.h"
#include "tilanux/networkmanager/network_model.h"

namespace settings::network {

// The networks the pages list: NetworkManager's, or the sample networks of
// --mock-network, which have no NetworkManager connection behind them.
class NetworkList
{
public:
    NetworkList();
    ~NetworkList();

    bool isMock() const { return !m_model; }
    const std::vector<tilanux::networkmanager::NetworkItem>& items() const;
    // One type of row, sorted for a list.
    std::vector<tilanux::networkmanager::NetworkItem> rows(tilanux::networkmanager::ConnectionType type) const;
    // The row whose key, connection path or SSID is the value.
    std::optional<tilanux::networkmanager::NetworkItem> find(const std::string& connectionPath,
                                                              const std::string& ssid = {}) const;

    tilanux::base::Signal<> changed;

private:
    std::unique_ptr<tilanux::networkmanager::NetworkModel> m_model;
    std::vector<tilanux::networkmanager::NetworkItem> m_mock;
    tilanux::base::Subscription m_subscription;
};

// The sample networks: a connected and a saved Wi-Fi network, two others,
// and two wired connections.
std::vector<tilanux::networkmanager::NetworkItem> mockNetworks();

} // namespace settings::network
