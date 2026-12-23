// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "NetworkReader.h"
#include "FileUtil.h"

namespace tilanux::resources {

NetworkReader::NetworkReader(std::string procRoot, std::string sysRoot)
    : m_procRoot(std::move(procRoot))
    , m_sysRoot(std::move(sysRoot))
{
}

void NetworkReader::sample(Metrics* metrics, double elapsed)
{
    std::unordered_map<std::string, std::pair<uint64_t, uint64_t>> networks;
    std::vector<NetworkInterface> interfaces;
    double download = 0;
    double upload = 0;
    uint64_t received = 0;
    uint64_t sent = 0;
    bool measured = false;
    bool comparable = true;
    const std::string devices = readFile(m_procRoot + "/net/dev");
    for (const std::string_view line : split(devices, '\n')) {
        const size_t separator = line.find(':');
        if (separator == std::string_view::npos)
            continue;
        const std::string name = validUtf8(trimmed(line.substr(0, separator)));
        const auto values = splitFields(line.substr(separator + 1));
        if (name == "lo" || values.size() < 16)
            continue;
        uint64_t rx = 0;
        uint64_t tx = 0;
        if (!parseNumber(values[0], &rx) || !parseNumber(values[8], &tx))
            continue;
        networks[name] = {rx, tx};
        const auto previous = m_previous.find(name);
        const bool known = previous != m_previous.end() && elapsed > 0
                           && rx >= previous->second.first && tx >= previous->second.second;
        const double rxRate = known ? byteRate(rx, previous->second.first, elapsed) : 0;
        const double txRate = known ? byteRate(tx, previous->second.second, elapsed) : 0;
        const std::string directory = m_sysRoot + "/class/net/" + name;
        const bool physical = fileExists(directory + "/device");
        if (physical) {
            measured = true;
            comparable &= known;
            download += rxRate;
            upload += txRate;
            received += rx;
            sent += tx;
        }
        NetworkInterface interface;
        interface.name = name;
        interface.state = validUtf8(trimmed(readFile(directory + "/operstate")));
        interface.address = validUtf8(trimmed(readFile(directory + "/address")));
        interface.download = rxRate;
        interface.upload = txRate;
        interface.received = rx;
        interface.sent = tx;
        interface.physical = physical;
        interface.ratesAvailable = known;
        interfaces.push_back(std::move(interface));
    }
    metrics->networkTotalsAvailable = measured;
    metrics->networkRatesAvailable = measured && comparable;
    metrics->download = download;
    metrics->upload = upload;
    metrics->received = received;
    metrics->sent = sent;
    metrics->interfaces = std::move(interfaces);

    m_previous = std::move(networks);
}

} // namespace tilanux::resources
