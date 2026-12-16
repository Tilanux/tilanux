// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>

namespace installer {
inline constexpr char kService[] = "org.tilanux.Installer";
inline constexpr char kPath[] = "/org/tilanux/Installer";
enum class Source : uint32_t { Offline, Network, Startup, Export };
enum class Stage : uint32_t { Idle, Acquire, Inspect, Select, Review, Prepare, Deploy, Verify, Complete, Failed };
} // namespace installer
