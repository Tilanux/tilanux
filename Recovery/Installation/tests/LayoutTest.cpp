// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "../Layout.h"

#include <limits>
#include <stdexcept>

using namespace tilanux::storage;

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
    Footprint input{300 * MiB, 400 * MiB, 40 * MiB, 64 * MiB, 5 * GiB, 0, 3 * GiB, 2 * GiB, MiB};
    auto space = requiredSpace(input);
    require(space.esp == 1280 * MiB && space.system == 32 * GiB
            && space.data == 8 * GiB && space.recovery == 4 * GiB, "Role minima");
    for (const uint32_t sector : {512U, 4096U}) {
        const Geometry disk{100 * GiB, sector, 4096};
        const Extent all{MiB, disk.bytes - 2 * MiB};
        const Extent esp{MiB, 80 * MiB};
        const Extent gap{100 * MiB + sector, 52 * GiB};
        auto plan = allocateRoles(disk, all, {}, input, {});
        require(plan.system.bytes == 64 * GiB && plan.recovery.start == disk.bytes - MiB - 4 * GiB,
                "Preferred System or Recovery position");
        auto dual = allocateRoles(disk, gap, {esp}, input, {});
        require(dual.esp.start == 101 * MiB && dual.system.bytes == 32 * GiB
                && dual.data.bytes > space.data && dual.recovery.start + dual.recovery.bytes == 52 * GiB + 100 * MiB,
                "Dedicated ESP and small System");
        reject([&] { allocateRoles(disk, gap, {esp, esp}, input, {}); });
        reject([&] { allocateRoles(disk, all, {esp}, input, {}); });
        reject([&] { allocateRoles(disk, {MiB, 45 * GiB}, {}, input, {}); });
        reject([&] { allocateRoles(disk, {MiB, UINT64_MAX - sector + 1}, {}, input, {}); });
        reject([&] { allocateRoles(disk, {MiB + 1, GiB}, {}, input, {}); });
        reject([&] { allocateRoles(disk, {sector, 90 * GiB}, {}, input, {}); });
        reject([&] { allocateRoles(disk, all, {}, input, {0, UINT64_MAX, 0, 0}); });
        plan.data.start += sector;
        reject([&] { validateLayout(disk, plan, input); });
    }
    input.expandedSystem = 18 * GiB;
    input.systemWorkspace = 21 * GiB;
    input.recoveryImages = 5 * GiB;
    input.onlinePayload = 7 * GiB;
    space = requiredSpace(input);
    require(space.system == 41 * GiB && space.recovery == 7 * GiB && space.data == 9 * GiB,
            "Online staging capacity");
    input.expandedSystem = UINT64_MAX;
    reject([&] { requiredSpace(input); });
    reject([&] { requiredSpace({}); });
}
