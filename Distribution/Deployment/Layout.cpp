// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Layout.h"

#include <algorithm>
#include <limits>

namespace tilanux::deployment {
namespace {
constexpr uint64_t MiB = 1ULL << 20;
constexpr uint64_t GiB = 1ULL << 30;

uint64_t align(uint64_t bytes)
{
    require(bytes <= std::numeric_limits<uint64_t>::max() - (MiB - 1), "alignment overflow");
    return (bytes + MiB - 1) & ~(MiB - 1);
}

uint64_t partitionBytes(uint64_t available)
{
    // Reserve an eighth plus a journal allowance for filesystem overhead.
    // Mounted capacity is checked independently before deployment.
    require(available && available <= (1ULL << 44), "unsupported volume size");
    return align(available + available / 8 + 256 * MiB);
}
} // namespace

Space requiredSpace(const Release &release, bool fresh)
{
    // Signed footprints and individual artifacts are bounded to 64 GiB.
    // Reserve current, previous and staged roots plus a working checkout.
    const uint64_t roots = fresh ? 4 : 2;
    const auto pool = roots * release.installedBytes + release.payload.size + 2 * GiB;
    const auto esp = (fresh ? 5 : 2) * std::max(release.system.size, release.rescue.size)
        + 2 * release.manager.size + 16 * MiB;
    const auto recovery = fresh ? 2 * (release.recoveryBytes + release.offlineBytes()) + 2 * GiB : 0;
    return {esp, std::max(12 * GiB, pool), recovery};
}

RoleLayout allocateRoles(uint64_t diskBytes, uint32_t sector, Extent region,
                         const std::vector<Extent> &existing, std::optional<Extent> sharedEsp,
                         const Space &required)
{
    require((sector == 512 || sector == 4096) && diskBytes % sector == 0 && diskBytes >= 2 * MiB,
            "unsupported disk geometry");
    require(existing.size() <= (sharedEsp ? 126U : 125U), "GPT entry limit");
    const auto end = [diskBytes, sector](Extent range) {
        require(range.start >= sector && range.start % sector == 0 && range.bytes && range.bytes % sector == 0
                && range.start < diskBytes && range.bytes <= diskBytes - range.start, "invalid extent");
        return range.start + range.bytes;
    };
    const auto limit = end(region);
    require(region.start >= MiB && limit <= diskBytes - MiB, "reserved GPT space");
    auto ordered = existing;
    ordered.push_back(region);
    std::sort(ordered.begin(), ordered.end(), [](Extent a, Extent b) { return a.start < b.start; });
    uint64_t previous = 0;
    for (const auto range : ordered) {
        require(range.start >= previous, "overlapping partitions");
        previous = end(range);
    }

    auto begin = align(region.start);
    const auto finish = limit & ~(MiB - 1);
    require(begin < finish, "empty region");
    Extent esp{};
    if (sharedEsp) {
        require(std::find(existing.begin(), existing.end(), *sharedEsp) != existing.end()
                && sharedEsp->bytes >= required.esp, "invalid shared ESP");
        esp = *sharedEsp;
    } else {
        esp = {begin, std::max(GiB, partitionBytes(required.esp))};
        require(esp.bytes <= finish - begin, "insufficient ESP space");
        begin += esp.bytes;
    }
    const auto recovery = partitionBytes(required.recovery);
    require(recovery <= finish - begin && partitionBytes(required.pool) <= finish - begin - recovery,
            "insufficient space for system and offline recovery");
    return {esp, {begin, finish - begin - recovery}, {finish - recovery, recovery}, sharedEsp.has_value()};
}
} // namespace tilanux::deployment
