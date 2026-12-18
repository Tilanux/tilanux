// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace tilanux::storage {
constexpr uint64_t MiB = 1ULL << 20;
constexpr uint64_t GiB = 1ULL << 30;
constexpr auto espType = "c12a7328-f81f-11d2-ba4b-00a0c93ec93b";
constexpr auto linuxType = "0fc63daf-8483-4772-8e79-3d69d8477de4";

void require(bool ok, const std::string &reason);

enum class Role : unsigned { Esp, System, Data, Recovery };
constexpr std::array roles{Role::Esp, Role::System, Role::Data, Role::Recovery};

struct Footprint {
    uint64_t normalPairs;     // Current and previous kernel + initramfs
    uint64_t recoveryPairs;   // Active and candidate
    uint64_t loaderAndTrust;
    uint64_t bootStaging;
    uint64_t expandedSystem;
    uint64_t systemWorkspace; // Include remaining clean transfer and package work
    uint64_t onlinePayload;
    uint64_t recoveryImages;   // Both compressed versions
    uint64_t recoveryStaging;
};

struct Extent {
    uint64_t start;
    uint64_t bytes;
    bool operator==(const Extent &) const = default;
};

struct Geometry {
    uint64_t bytes;
    uint32_t logical;
    uint32_t physical;
    bool operator==(const Geometry &) const = default;
};

struct Capacity {
    uint64_t esp;
    uint64_t system;
    uint64_t data;
    uint64_t recovery;
};

struct Layout {
    Extent esp;
    Extent system;
    Extent data;
    Extent recovery;
    const Extent &operator[](Role role) const;
    bool operator==(const Layout &) const = default;
};

Capacity requiredSpace(const Footprint &input);
Layout allocateRoles(Geometry disk, Extent region, const std::vector<Extent> &existing,
                     const Footprint &input, Capacity filesystemOverhead);
void validateVolumes(Geometry disk, const Layout &layout, Capacity minimum);
void validateLayout(Geometry disk, const Layout &layout, const Footprint &input);
} // namespace tilanux::storage
