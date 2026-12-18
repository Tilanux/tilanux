// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once
#include "Release.h"

namespace tilanux::installation {
enum class Policy { Fresh, PreserveUserData, CleanInstallation };
std::string name(Policy policy);
Policy policyFor(const std::string &text);

using Parts = std::array<Partition, 4>;
constexpr Capacity overhead{32 * MiB, 2 * GiB, 512 * MiB, 384 * MiB};

struct Source {
    bool external;
    Path device;
    std::string token;
    std::string partition;
    std::string filesystem;
    std::string loop;
    uint64_t generation;
    bool operator==(const Source &) const = default;
};
Source runningSource();

struct Target {
    Disk disk;
    Extent gap{};
    Parts parts{};
    Json association;
    Json interrupted;
    bool fresh() const { return gap.bytes > 0; }
    bool dataFormatted() const;
    Json description() const;
};

struct Inspection {
    Source source;
    std::vector<Disk> disks;
    std::vector<Target> targets;
    std::string diagnostic;
    void verify() const;
};
Inspection inspect();

class Mounts {
public:
    Mounts() { paths.reserve(12); }
    ~Mounts();
    Mounts(const Mounts &) = delete;
    Mounts &operator=(const Mounts &) = delete;
    void attach(const Disk &, const Partition &, const Path &, bool ro, bool executable = false);
    void bind(const Path &path, const Path &target);
    void manageSource();
    void release(const Path &path);
    void close();
private:
    std::vector<Path> paths;
    bool managing = false;
};

inline const Path systemRoot = work / "system";
inline const Path home = work / "data";
inline const Path rescue = work / "recovery";
inline const Path esp = work / "esp";
inline const Path staging = home / ".tilanux/acquisition";
inline constexpr auto associationFile = "installation-association.json";

Json association(const Disk &, const Parts &, const std::string &installation);
void checkRoles(const Target &, const Source &, const Footprint &);
void checkVolume(const Disk &, const Partition &, const Path &, uint64_t required = 0);
void format(const Disk &, const Partition &, const std::string &id);
struct Plan {
    Inspection inspection;
    size_t selection;
    Policy policy;
    Release release;
    Json summary;
    std::string id;
    std::string accountState;
    std::vector<std::string> requested;
    void selectPackages(const std::string &selection);
    Target &target() { return inspection.targets.at(selection); }
    void acquireFiles(std::stop_token, const Progress &);
    void cancel();
    void commit(std::stop_token, const Progress &);
};
Plan prepare(const Inspection &, size_t, Policy, std::stop_token);
} // namespace tilanux::installation
