// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "../Layout.h"

#include <limits>
#include <stdexcept>

using namespace tilanux::deployment;

namespace {
void reject(auto operation)
{
    try {
        operation();
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::logic_error("invalid layout accepted");
}
} // namespace

int main()
{
    constexpr uint64_t MiB = 1ULL << 20;
    constexpr uint64_t GiB = 1ULL << 30;
    constexpr uint64_t disk = 80 * GiB;
    Release release{};
    release.installedBytes = 4 * GiB;
    release.recoveryBytes = 3 * GiB;
    release.system.size = 200 * MiB;
    release.rescue.size = 180 * MiB;
    release.payload.size = 3 * GiB;
    release.runtime.size = 2 * GiB;
    release.manager.size = MiB;
    const Space space = requiredSpace(release, true);
    require(space.pool == 21 * GiB && space.esp == 1018 * MiB
            && space.recovery == 8 * GiB + 2 * release.offlineBytes(), "wrong footprint");
    const Extent all{MiB, disk - 2 * MiB};
    const Extent shared{MiB, 2 * GiB};
    for (const uint32_t sector : {512U, 4096U}) {
        const auto layout = allocateRoles(disk, sector, all, {}, {}, space);
        require(!layout.reuseEsp && layout.esp.start == MiB && layout.esp.bytes >= space.esp
                && layout.pool.start == MiB + layout.esp.bytes && layout.pool.bytes >= space.pool
                && layout.recovery.start == layout.pool.start + layout.pool.bytes
                && layout.recovery.bytes >= space.recovery
                && layout.recovery.start + layout.recovery.bytes == disk - MiB, "new disk");
        const Extent gap{12 * GiB + sector, 60 * GiB};
        const Extent other{3 * GiB, 9 * GiB};
        const auto dual = allocateRoles(disk, sector, gap, {shared, other}, shared, space);
        require(dual.reuseEsp && dual.esp == shared && dual.pool.start == 12 * GiB + MiB
                && dual.recovery.start + dual.recovery.bytes == 72 * GiB, "shared disk");
        reject([&] { allocateRoles(disk, sector, gap, {other}, shared, space); });
        reject([&] { allocateRoles(disk, sector, gap, {other, other}, {}, space); });
        reject([&] { allocateRoles(disk, sector, all, {other}, {}, space); });
        reject([&] { allocateRoles(disk, sector, {MiB, GiB}, {}, {}, space); });
        reject([&] { allocateRoles(disk, sector, {MiB, UINT64_MAX - sector + 1}, {}, {}, space); });
        reject([&] { allocateRoles(disk, sector, {MiB + 1, GiB}, {}, {}, space); });
    }
    reject([&] { allocateRoles(disk, 1024, all, {}, {}, space); });
    release.delta = "partial.delta";
    reject([&] { requiredSpace(release, true); });
    require(requiredSpace(release, false).recovery == 0, "delta updated recovery");
}
