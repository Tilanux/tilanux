// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Metrics.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <utility>

namespace tilanux::resources {

class NetworkReader
{
public:
    NetworkReader(std::string procRoot, std::string sysRoot);

    void sample(Metrics* metrics, double elapsed);

private:
    std::string m_procRoot;
    std::string m_sysRoot;
    std::unordered_map<std::string, std::pair<uint64_t, uint64_t>> m_previous;
};

} // namespace tilanux::resources
