// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBusTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace installer {

inline constexpr uint64_t kMiB = uint64_t(1) << 20;
// The least for the system partition, the system and its updates.
inline constexpr uint64_t kMinimumRootSize = 12'000'000'000;
inline constexpr uint64_t kMinimumEspSize = 32 * kMiB;
inline constexpr uint64_t kEspSize = 512 * kMiB;

// What a partition is for, besides a directory: swap, or the space GRUB's
// core takes on a GPT disk booted by a BIOS.
inline constexpr char kMountSwap[] = "swap";
inline constexpr char kMountBiosBoot[] = "bios-boot";

// The subvolumes the installer creates in a Btrfs system partition it
// formats: the system in @ and, unless /home has a partition of its own, the
// home directories in @home beside it, so that a snapshot of @ holds the
// system and nothing else.
inline constexpr char kSystemSubvolume[] = "@";
inline constexpr char kHomeSubvolume[] = "@home";

// The mount points a partition can be given, in the order offered.
const std::vector<std::string>& mountPoints();
// The file systems a partition can be formatted with, in the order offered.
const std::vector<std::string>& fileSystems();

struct ExistingPartition
{
    int number = 0;
    std::string path;
    // In bytes.
    uint64_t start = 0;
    uint64_t size = 0;
    // A GPT type GUID or an MBR type such as "83", lower case.
    std::string type;
    std::string fsType;
    std::string label;
};

// A disk as sfdisk and blkid see it.
struct DiskLayout
{
    std::string disk;
    uint64_t size = 0;
    uint64_t sectorSize = 512;
    // "gpt", "dos", or empty without a partition table.
    std::string table;
    std::vector<ExistingPartition> partitions;
    std::string snapshot;
    uint64_t sequence = 0;
};

tilanux::base::dbus::VariantMap toMap(const DiskLayout& layout);
std::optional<DiskLayout> layoutFromMap(const tilanux::base::dbus::VariantMap& map);

// A top-level Btrfs subvolume and where it is mounted, by name.
struct BtrfsSubvolume
{
    std::string name;
    std::string mountPoint;

    bool operator==(const BtrfsSubvolume&) const = default;
};

// One partition as it will be: one there now that is kept, or a new one.
struct PlannedPartition
{
    // 0 for a new partition.
    int number = 0;
    uint64_t start = 0;
    uint64_t size = 0;
    // Empty when nothing is mounted from it.
    std::string mountPoint;
    // Always for a new partition with a file system.
    bool format = false;
    // What it is formatted with; what it has when kept.
    std::string fsType;
    // The existing partition's, for showing it.
    std::string path;
    std::string label;
    std::string existingFsType;
    std::string type;
    // The subvolumes to create in it and mount by name, in that order: set by
    // the plan for a Btrfs system partition it formats, empty for any other.
    std::vector<BtrfsSubvolume> subvolumes;

    bool isNew() const { return number == 0; }
};

// What keeps a plan's system from having recovery protection (system
// snapshots that undo a failed update); None when nothing does.
enum class RecoveryObstacle {
    None,
    // No partition is given "/".
    NoSystemPartition,
    // The partition for "/" has another file system.
    SystemNotBtrfs,
    // The partition for "/" is kept as it is rather than formatted.
    SystemNotFormatted,
    // "/" is not mounted from the subvolume @.
    SystemNotInSubvolume,
    // A directory a snapshot of @ must hold has a partition of its own.
    SeparateBoot,
    SeparateUsr,
    SeparateVar,
    SeparateOpt,
    // /home is neither a partition of its own nor a subvolume beside @.
    HomeInsideSystem,
};

// The changes to make to one disk, kept as the partitions it will have. Edits
// apply to it in memory; nothing touches the disk until it is installed.
class PartitionPlan
{
public:
    struct Region
    {
        uint64_t start = 0;
        uint64_t size = 0;
    };

    PartitionPlan() = default;
    explicit PartitionPlan(DiskLayout layout);
    // A new GPT table with a 512 MiB EFI system partition, or a 1 MiB BIOS
    // boot partition, and the rest one Btrfs partition for the system with
    // @ and @home. No swap partition: the installed system swaps to zram.
    static PartitionPlan eraseDisk(DiskLayout layout, bool uefi);

    const DiskLayout& layout() const { return m_layout; }
    bool hasNewTable() const { return m_newTable; }
    // "gpt" or "dos"; empty while the disk has none and none is planned.
    std::string table() const;
    // By start.
    const std::vector<PlannedPartition>& partitions() const { return m_partitions; }
    // Existing partitions to delete.
    const std::vector<int>& deleted() const { return m_deleted; }
    // Unused space of at least a MiB, its edges on whole MiBs.
    std::vector<Region> freeRegions() const;

    // Deletes everything for an empty GPT table.
    void clearTable();
    bool remove(size_t index);
    // A new partition at the start of a free region; the size is rounded down
    // to whole MiBs and cut to the region. False when there is no room there.
    bool add(uint64_t start, uint64_t size, std::string mountPoint, std::string fsType);
    // An existing partition's use; a new one keeps being formatted.
    bool assign(size_t index, std::string mountPoint, bool format, std::string fsType);

    // What keeps the plan from being installed, for the user; empty when
    // nothing does.
    std::string problem(bool uefi) const;
    // What keeps the installed system from having recovery protection; the
    // same rule the Recovery component applies to the mounted system
    // (tilanux::recovery::assessLayout), here applied to the plan.
    RecoveryObstacle recoveryObstacle() const;
    bool recoveryCapable() const { return recoveryObstacle() == RecoveryObstacle::None; }
    // The partitions that will be erased, by path or as "new partition".
    std::vector<std::string> erasedPartitions() const;

    tilanux::base::dbus::VariantMap toMap() const;
    // The plan sent as toMap() made again on the disk as it is now; empty
    // when it does not fit that disk.
    static std::optional<PartitionPlan> fromMap(const tilanux::base::dbus::VariantMap& map, DiskLayout layout);

private:
    void sort();
    // Sets each partition's subvolumes from the mount points; after every
    // change to them.
    void describeSubvolumes();
    uint64_t firstUsable() const;
    uint64_t lastUsable() const;

    DiskLayout m_layout;
    bool m_newTable = false;
    std::vector<int> m_deleted;
    std::vector<PlannedPartition> m_partitions;
};

// The partition type sfdisk takes for a new partition used for this, on a
// GPT or an MBR table alike.
std::string partitionType(const std::string& mountPoint);

} // namespace installer
