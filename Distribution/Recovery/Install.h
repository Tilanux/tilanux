// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "Layout.h"
#include "common/Recovery.h"

#include <functional>
#include <stop_token>

struct fdisk_context;

namespace tilanux::recovery {
using namespace deployment;
using installer::Stage;
using installer::Source;

struct Partition {
    unsigned number;
    std::string type;
    std::string guid;
    Extent range;
    std::string attributes;
    std::string format;
    std::string uuid;
    bool operator==(const Partition &) const = default;
};

struct Disk {
    Path node;
    Path topology;
    std::string device;
    uint64_t generation;
    uint64_t bytes;
    uint32_t sector;
    uint32_t physical;
    std::string model;
    std::string serial;
    std::string wwn;
    std::string guid;
    std::vector<Partition> parts;
    bool operator==(const Disk &) const = default;
};

enum class Mode { Whole, Free, Preserve, EraseSystem, Previous, Default, Export };
struct Plan {
    Disk disk;
    Mode mode;
    std::vector<Partition> roles;
    std::string title;
    std::string effects;
    std::string challenge;
    bool administrator = false;
};

using Progress = std::function<void(Stage, const std::string &)>;
inline const Path work = "/run/tilanux";
inline const Path downloads = work / "download";
// Only changes the in-memory table. The worker revalidates before writing.
void stageTable(fdisk_context *context, const Plan &plan);
Path offlineDirectory();
Release acquire(Source source, std::stop_token cancel, const Progress &progress);
std::vector<Plan> inspect(Source source, const Release *release, std::string &diagnostics);
void executePlan(const Plan &plan, const Release *release, Source source, const std::string &job,
                 const Progress &progress, const std::string &user, int credential);
bool needsAdministrator();
void authenticateAdministrator(const std::string &user, int descriptor);
} // namespace tilanux::recovery
