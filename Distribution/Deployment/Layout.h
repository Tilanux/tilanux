// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "Release.h"

#include <optional>

namespace tilanux::deployment {
struct Space {
    uint64_t esp;
    uint64_t pool;
    uint64_t recovery;
};

Space requiredSpace(const Release &release, bool fresh);

struct Extent {
    uint64_t start;
    uint64_t bytes;
    bool operator==(const Extent &) const = default;
};

struct RoleLayout {
    Extent esp;
    Extent pool;
    Extent recovery;
    bool reuseEsp;
};

// All offsets and lengths in bytes. The selected region is a half-open
// interval within GPT usable space. Existing partitions are never resized.
RoleLayout allocateRoles(uint64_t diskBytes, uint32_t sector, Extent region,
                         const std::vector<Extent> &existing, std::optional<Extent> sharedEsp,
                         const Space &required);
} // namespace tilanux::deployment
