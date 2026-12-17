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
std::array<Partition, 4> resolve(const std::vector<Disk> &disks, const Association &expected,
                                 const Footprint &input);
class Handle {
public:
    explicit Handle(const Path &path, int flags);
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
    MountedRole(const Disk &disk, const Partition &part, Role role, const Path &mountpoint);
    void verify(uint64_t requiredFree) const;
    int directory() const { return root.fd; }

private:
    Disk disk;
    Partition part;
    Path path;
    Handle device;
    Handle volume;
    Handle root;
};

// Only stages in libfdisk memory. Write authority belongs to the transaction.
std::array<Partition, 4> stageTable(fdisk_context *context, const Geometry &geometry, Extent region,
                                    const Footprint &input, Capacity overhead);
} // namespace tilanux::storage
