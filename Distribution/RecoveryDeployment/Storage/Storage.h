// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "Layout.h"

#include <filesystem>

struct fdisk_context;

namespace tilanux::storage {
namespace fs = std::filesystem;
using Path = fs::path;

struct Partition {
    unsigned number;
    std::string type;
    std::string guid;
    Extent range;
    std::string attributes;
    std::string format;
    std::string uuid;
    std::string version;
    bool operator==(const Partition &) const = default;
};

struct Disk {
    Path node;
    Path topology;
    std::string device;
    uint64_t generation;
    Geometry geometry;
    std::string model;
    std::string serial;
    std::string wwn;
    std::string guid;
    std::vector<Partition> parts;
    bool operator==(const Disk &) const = default;
};

struct Identity {
    std::string partition;
    std::string filesystem;
};

struct Association {
    std::string disk;
    std::array<Identity, 4> volumes;
};

std::vector<Disk> inventory();
// A guard can only select a role from a fully reconciled association.
class ResolvedLayout {
public:
    const Disk &disk() const { return source; }
    const Partition &operator[](Role role) const { return selected.at(static_cast<size_t>(role)); }

private:
    ResolvedLayout() = default;
    Disk source;
    std::array<Partition, 4> selected{};
    friend ResolvedLayout resolveInstalled(const std::vector<Disk> &, const Association &);
};

ResolvedLayout resolveInstalled(const std::vector<Disk> &, const Association &);
ResolvedLayout resolve(const std::vector<Disk> &disks, const Association &expected, const Footprint &input);

class Handle {
public:
    explicit Handle(const Path &path, int flags, mode_t mode = 0);
    ~Handle();
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;
    const int fd;
};

std::string line(const Path &path);
Path node(const Disk &disk, unsigned part);
void sameDisk(const Disk &disk, const Handle &file);
void samePartition(const Disk &disk, const Partition &part, const Handle &file);
void identify(Partition &part, const Handle &file);

class MountedRole {
public:
    MountedRole(const ResolvedLayout &layout, Role role, const Path &mountpoint);
    void verify(uint64_t requiredFree) const;
    int directory(uint64_t requiredFree) const;

private:
    Disk disk;
    Partition part;
    Path path;
    Handle device;
    Handle volume;
    Handle root;
};

// Hold the selected whole disk exclusively while checking a fresh layout.
// The boot source is a pinned containing disk, never a UI device name.
class FreshTarget {
public:
    FreshTarget(const Disk &target, const Disk &source);
    std::array<Partition, 4> plan(Extent region, const Footprint &input, Capacity overhead) const;

private:
    void verify() const;
    Disk target;
    Disk source;
    Handle origin;
    Handle device;
};

void createRoles(const Disk &disk, Extent region, const Footprint &input, Capacity overhead,
                 const std::array<Partition, 4> &confirmed);

// Only stages in libfdisk memory. Write authority belongs to the transaction.
std::array<Partition, 4> stageTable(fdisk_context *context, const Geometry &geometry, Extent region,
                                    const Footprint &input, Capacity overhead,
                                    const std::array<Partition, 4> *expected = nullptr);
} // namespace tilanux::storage
