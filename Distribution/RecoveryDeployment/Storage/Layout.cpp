// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Layout.h"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace tilanux::storage {
void require(bool ok, const std::string &reason)
{
    if (!ok)
        throw std::runtime_error(reason);
}

namespace {
uint64_t add(uint64_t a, uint64_t b)
{
    require(b <= UINT64_MAX - a, "Storage size overflow");
    return a + b;
}

uint64_t roundUp(uint64_t value, uint64_t unit)
{
    const auto tail = value % unit;
    return tail ? add(value, unit - tail) : value;
}

uint64_t alignment(Geometry disk)
{
    require((disk.logical == 512 || disk.logical == 4096) && disk.physical >= disk.logical
            && std::has_single_bit(disk.physical) && disk.bytes % disk.logical == 0
            && disk.bytes > 2 * MiB, "Unsupported storage geometry");
    return std::max<uint64_t>(MiB, disk.physical);
}

uint64_t end(Geometry disk, Extent extent)
{
    // Standard 128-entry GPT. libfdisk also checks the actual usable LBAs.
    const auto table = 128 * 128;
    const auto limit = disk.bytes - disk.logical - table;
    require(extent.start >= 2 * disk.logical + table && extent.start % disk.logical == 0
            && extent.bytes && extent.bytes % disk.logical == 0
            && extent.start < limit && extent.bytes <= limit - extent.start, "Invalid GPT extent");
    return extent.start + extent.bytes;
}

Capacity needed(const Footprint &f)
{
    require(f.normalPairs && f.recoveryPairs && f.loaderAndTrust && f.bootStaging
            && f.expandedSystem && f.onlinePayload && f.recoveryImages && f.recoveryStaging,
            "Incomplete storage measurements");
    const auto boot = add(add(f.normalPairs, f.recoveryPairs), add(f.loaderAndTrust, f.bootStaging));
    const auto work = std::max({f.expandedSystem, 8 * GiB, f.systemWorkspace});
    return {add(boot, 256 * MiB), add(add(f.expandedSystem, work), 2 * GiB),
            add(f.onlinePayload, 2 * GiB), add(add(f.recoveryImages, f.recoveryStaging), GiB)};
}

Capacity partitionSizes(const Footprint &input, Capacity overhead)
{
    const auto n = needed(input);
    return {roundUp(std::max(GiB, add(n.esp, overhead.esp)), 256 * MiB),
            roundUp(std::max(32 * GiB, add(n.system, overhead.system)), GiB),
            roundUp(std::max(8 * GiB, add(n.data, overhead.data)), GiB),
            roundUp(std::max(4 * GiB, add(n.recovery, overhead.recovery)), GiB)};
}
} // namespace

const Extent &Layout::operator[](Role role) const
{
    switch (role) {
    case Role::Esp: return esp;
    case Role::System: return system;
    case Role::Data: return data;
    case Role::Recovery: return recovery;
    }
    throw std::invalid_argument("Invalid role");
}

Capacity requiredSpace(const Footprint &input)
{
    return partitionSizes(input, {});
}

void validateLayout(Geometry disk, const Layout &layout, const Footprint &input)
{
    validateVolumes(disk, layout, requiredSpace(input));
}

void validateVolumes(Geometry disk, const Layout &layout, Capacity minimum)
{
    const auto unit = alignment(disk);
    require(layout.esp.bytes >= minimum.esp && layout.system.bytes >= minimum.system
            && layout.data.bytes >= minimum.data && layout.recovery.bytes >= minimum.recovery,
            "Undersized volume");
    uint64_t previous = 0;
    for (const auto role : roles) {
        const auto range = layout[role];
        require(range.start % unit == 0 && range.bytes % unit == 0
                && (!previous || range.start == previous), "Misaligned or disjoint layout");
        previous = end(disk, range);
    }
}

Layout allocateRoles(Geometry disk, Extent region, const std::vector<Extent> &existing,
                     const Footprint &input, Capacity filesystemOverhead)
{
    const auto unit = alignment(disk);
    require(existing.size() <= 128 - roles.size(), "GPT entry limit");
    const auto first = roundUp(region.start, unit);
    const auto limit = end(disk, region) / unit * unit;
    auto ordered = existing;
    ordered.push_back(region);
    std::sort(ordered.begin(), ordered.end(), [](Extent a, Extent b) { return a.start < b.start; });
    uint64_t previous = 0;
    for (const auto range : ordered) {
        require(range.start >= previous, "Overlapping partitions");
        previous = end(disk, range);
    }
    const auto space = partitionSizes(input, filesystemOverhead);
    const auto esp = roundUp(space.esp, unit);
    const auto recovery = roundUp(space.recovery, unit);
    const auto minimum = roundUp(space.system, unit);
    const auto data = roundUp(space.data, unit);
    const auto begin = add(first, esp);
    require(begin < limit && add(add(minimum, data), recovery) <= limit - begin,
            "Insufficient space for all four volumes");
    const auto last = limit - recovery;
    const auto preferred = std::max(64 * GiB, minimum);
    const auto system = preferred <= last - begin - data ? preferred : minimum;
    Layout layout{{first, esp}, {begin, system}, {begin + system, last - begin - system}, {last, recovery}};
    validateLayout(disk, layout, input);
    return layout;
}
} // namespace tilanux::storage
