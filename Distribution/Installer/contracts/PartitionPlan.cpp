// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "PartitionPlan.h"

#include "base/I18n.h"

#include <algorithm>
#include <set>
#include <utility>

namespace dbus = tilanux::base::dbus;
using tilanux::i18n::format;
using tilanux::i18n::tr;

static constexpr char kBiosBootType[] = "21686148-6449-6e6f-744e-656564454649";

// Values within a MiB of the top of the range round down instead of
// wrapping; no disk is that large, so they only ever reject a region.
static uint64_t alignUp(uint64_t value)
{
    if (value > UINT64_MAX - (installer::kMiB - 1))
        return UINT64_MAX / installer::kMiB * installer::kMiB;
    return (value + installer::kMiB - 1) / installer::kMiB * installer::kMiB;
}

static uint64_t alignDown(uint64_t value)
{
    return value / installer::kMiB * installer::kMiB;
}

// The first byte after the partition; empty when start + size overflows.
static std::optional<uint64_t> endOf(uint64_t start, uint64_t size)
{
    if (size > UINT64_MAX - start)
        return std::nullopt;
    return start + size;
}

static bool isDirectory(const std::string& mountPoint)
{
    return !mountPoint.empty() && mountPoint.front() == '/';
}

// Kept as they are, these hold data worth keeping; anything else is part of
// the system and starts empty.
static bool canKeep(const std::string& mountPoint)
{
    return mountPoint == "/home" || mountPoint == "/boot/efi" || mountPoint == installer::kMountSwap;
}

static bool isLinuxFileSystem(const std::string& fsType)
{
    return fsType == "ext4" || fsType == "btrfs" || fsType == "xfs";
}

template<typename T>
static T value(const dbus::VariantMap& map, const char* key, T fallback = T())
{
    const auto found = map.find(key);
    return found == map.end() ? fallback : found->second.value<T>(fallback);
}

template<typename T>
static std::optional<T> field(const dbus::VariantMap& map, const char* key)
{
    const auto found = map.find(key);
    return found == map.end() ? std::nullopt : found->second.get<T>();
}

static dbus::VariantMap subvolumeToMap(const installer::BtrfsSubvolume& subvolume)
{
    return {
            {"name", dbus::Variant(subvolume.name)},
            {"mountPoint", dbus::Variant(subvolume.mountPoint)},
    };
}

// The subvolumes as sent, each exactly a name and a mount point and one of
// the pairs the installer creates; empty when any entry is anything else.
static std::optional<std::vector<installer::BtrfsSubvolume>> subvolumesFromMap(
        const std::vector<dbus::VariantMap>& entries)
{
    std::vector<installer::BtrfsSubvolume> subvolumes;
    for (const dbus::VariantMap& entry : entries) {
        const std::optional<std::string> name = field<std::string>(entry, "name");
        const std::optional<std::string> mountPoint = field<std::string>(entry, "mountPoint");
        if (entry.size() != 2 || !name || !mountPoint)
            return std::nullopt;
        const bool known = (*name == installer::kSystemSubvolume && *mountPoint == "/")
                || (*name == installer::kHomeSubvolume && *mountPoint == "/home");
        if (!known)
            return std::nullopt;
        subvolumes.push_back({*name, *mountPoint});
    }
    return subvolumes;
}

namespace installer {

const std::vector<std::string>& mountPoints()
{
    static const std::vector<std::string> points {"/",    "/boot/efi", "/home", "/boot",    "/var",
                                                  "/opt", "/srv",      "/tmp",  kMountSwap, kMountBiosBoot};
    return points;
}

const std::vector<std::string>& fileSystems()
{
    static const std::vector<std::string> types {"ext4", "btrfs", "xfs", "vfat", "swap"};
    return types;
}

dbus::VariantMap toMap(const DiskLayout& layout)
{
    std::vector<dbus::VariantMap> partitions;
    for (const ExistingPartition& partition : layout.partitions) {
        partitions.push_back({
                {"number", dbus::Variant(int32_t(partition.number))},
                {"path", dbus::Variant(partition.path)},
                {"start", dbus::Variant(partition.start)},
                {"size", dbus::Variant(partition.size)},
                {"type", dbus::Variant(partition.type)},
                {"fsType", dbus::Variant(partition.fsType)},
                {"label", dbus::Variant(partition.label)},
        });
    }
    return {
            {"disk", dbus::Variant(layout.disk)},
            {"snapshot", dbus::Variant(layout.snapshot)},
            {"size", dbus::Variant(layout.size)},
            {"sectorSize", dbus::Variant(layout.sectorSize)},
            {"table", dbus::Variant(layout.table)},
            {"partitions", dbus::Variant(partitions)},
    };
}

std::optional<DiskLayout> layoutFromMap(const dbus::VariantMap& map)
{
    DiskLayout layout;
    layout.snapshot = value<std::string>(map, "snapshot");
    layout.disk = value<std::string>(map, "disk");
    layout.size = value<uint64_t>(map, "size");
    layout.sectorSize = value<uint64_t>(map, "sectorSize", 512);
    layout.table = value<std::string>(map, "table");
    if (layout.disk.empty() || layout.size == 0 || layout.sectorSize < 512 || kMiB % layout.sectorSize)
        return std::nullopt;
    for (const dbus::VariantMap& entry : value<std::vector<dbus::VariantMap>>(map, "partitions")) {
        ExistingPartition partition;
        partition.number = value<int32_t>(entry, "number");
        partition.path = value<std::string>(entry, "path");
        partition.start = value<uint64_t>(entry, "start");
        partition.size = value<uint64_t>(entry, "size");
        if (partition.number <= 0 || partition.size == 0 || partition.start >= layout.size
            || partition.size > layout.size - partition.start)
            return std::nullopt;
        partition.type = value<std::string>(entry, "type");
        partition.fsType = value<std::string>(entry, "fsType");
        partition.label = value<std::string>(entry, "label");
        layout.partitions.push_back(std::move(partition));
    }
    return layout;
}

PartitionPlan::PartitionPlan(DiskLayout layout)
    : m_layout(std::move(layout))
{
    for (const ExistingPartition& existing : m_layout.partitions) {
        PlannedPartition partition;
        partition.number = existing.number;
        partition.start = existing.start;
        partition.size = existing.size;
        partition.fsType = existing.fsType;
        partition.path = existing.path;
        partition.label = existing.label;
        partition.existingFsType = existing.fsType;
        partition.type = existing.type;
        m_partitions.push_back(std::move(partition));
    }
    sort();
    describeSubvolumes();
}

PartitionPlan PartitionPlan::eraseDisk(DiskLayout layout, bool uefi)
{
    PartitionPlan plan(std::move(layout));
    plan.clearTable();
    const uint64_t start = plan.firstUsable();
    if (uefi)
        plan.add(start, kEspSize, "/boot/efi", "vfat");
    else
        plan.add(start, kMiB, kMountBiosBoot, {});
    const auto regions = plan.freeRegions();
    if (regions.empty())
        return plan;
    const Region rest = regions.back();
    plan.add(rest.start, rest.size, "/", "btrfs");
    return plan;
}

std::string PartitionPlan::table() const
{
    return m_newTable ? "gpt" : m_layout.table;
}

uint64_t PartitionPlan::firstUsable() const
{
    return kMiB;
}

uint64_t PartitionPlan::lastUsable() const
{
    // The backup GPT header and table take the disk's last sectors.
    if (m_layout.size < kMiB)
        return 0;
    return alignDown(table() == "gpt" ? m_layout.size - kMiB : m_layout.size);
}

std::vector<PartitionPlan::Region> PartitionPlan::freeRegions() const
{
    std::vector<Region> regions;
    if (table().empty())
        return regions;
    uint64_t cursor = firstUsable();
    const auto addGap = [&regions](uint64_t from, uint64_t to) {
        const uint64_t start = alignUp(from);
        const uint64_t end = alignDown(to);
        if (end > start && end - start >= kMiB)
            regions.push_back({start, end - start});
    };
    for (const PlannedPartition& partition : m_partitions) {
        addGap(cursor, std::min(partition.start, lastUsable()));
        cursor = std::max(cursor, partition.start + partition.size);
    }
    addGap(cursor, lastUsable());
    return regions;
}

void PartitionPlan::clearTable()
{
    m_newTable = true;
    m_deleted.clear();
    m_partitions.clear();
    describeSubvolumes();
}

bool PartitionPlan::remove(size_t index)
{
    if (index >= m_partitions.size())
        return false;
    if (!m_partitions[index].isNew())
        m_deleted.push_back(m_partitions[index].number);
    m_partitions.erase(m_partitions.begin() + long(index));
    describeSubvolumes();
    return true;
}

bool PartitionPlan::add(uint64_t start, uint64_t size, std::string mountPoint, std::string fsType)
{
    for (const Region& region : freeRegions()) {
        const uint64_t end = region.start + region.size;
        if (start < region.start || start >= end)
            continue;
        const uint64_t aligned = alignUp(start);
        if (aligned >= end)
            return false;
        const uint64_t length = std::min(alignDown(size), end - aligned);
        if (length < kMiB)
            return false;
        PlannedPartition partition;
        partition.start = aligned;
        partition.size = length;
        partition.mountPoint = std::move(mountPoint);
        partition.fsType = partition.mountPoint == kMountBiosBoot ? std::string() : std::move(fsType);
        partition.format = !partition.fsType.empty();
        m_partitions.push_back(std::move(partition));
        sort();
        describeSubvolumes();
        return true;
    }
    return false;
}

bool PartitionPlan::assign(size_t index, std::string mountPoint, bool format, std::string fsType)
{
    if (index >= m_partitions.size())
        return false;
    PlannedPartition& partition = m_partitions[index];
    partition.mountPoint = std::move(mountPoint);
    if (partition.mountPoint == kMountBiosBoot) {
        // The boot loader writes its core image there raw: the plan neither
        // formats it nor uses what it held, whatever the request says, so a
        // plan sent and made again is the same plan.
        partition.fsType.clear();
        partition.format = false;
    } else if (partition.isNew()) {
        partition.fsType = std::move(fsType);
        partition.format = !partition.fsType.empty();
    } else if (format && !partition.mountPoint.empty()) {
        partition.fsType = std::move(fsType);
        partition.format = !partition.fsType.empty();
    } else {
        partition.fsType = partition.existingFsType;
        partition.format = false;
    }
    describeSubvolumes();
    return true;
}

std::string PartitionPlan::problem(bool uefi) const
{
    if (table().empty())
        return tr("The disk has no partition table. Create one first.");
    if (table() == "dos" && m_partitions.size() > 4)
        return tr("A disk with an MBR partition table holds at most four partitions.");

    // Every partition inside the disk; every new one on whole MiBs, inside
    // the usable space and apart from all others. No sum may wrap.
    for (const PlannedPartition& partition : m_partitions) {
        const std::optional<uint64_t> end = endOf(partition.start, partition.size);
        if (!end || partition.size == 0 || *end > m_layout.size)
            return tr("A partition lies outside the disk. Review the partitions again.");
        if (!partition.isNew())
            continue;
        if (partition.start % kMiB || partition.size % kMiB || partition.start < firstUsable()
            || *end > lastUsable())
            return tr("A partition lies outside the disk. Review the partitions again.");
        for (const PlannedPartition& other : m_partitions) {
            const std::optional<uint64_t> otherEnd = endOf(other.start, other.size);
            if (&other != &partition && (!otherEnd || (other.start < *end && partition.start < *otherEnd)))
                return tr("Two partitions overlap. Review the partitions again.");
        }
    }

    std::set<std::string> used;
    const PlannedPartition* root = nullptr;
    const PlannedPartition* esp = nullptr;
    const PlannedPartition* biosBoot = nullptr;
    for (const PlannedPartition& partition : m_partitions) {
        const std::string& mountPoint = partition.mountPoint;
        if (mountPoint.empty())
            continue;
        if (std::find(mountPoints().begin(), mountPoints().end(), mountPoint) == mountPoints().end())
            return format(tr("“{mount}” is not a mount point the system can use."), {{"mount", mountPoint}});
        if (!used.insert(mountPoint).second)
            return format(tr("Two partitions are given “{mount}”."), {{"mount", mountPoint}});
        if (mountPoint == "/")
            root = &partition;
        else if (mountPoint == "/boot/efi")
            esp = &partition;
        else if (mountPoint == kMountBiosBoot)
            biosBoot = &partition;

        if (mountPoint == kMountBiosBoot) {
            if (table() != "gpt")
                return tr("Only a disk with a GPT partition table needs a BIOS boot partition.");
            if (!partition.isNew() && partition.type != kBiosBootType)
                return tr("Only a new partition, or one made for it, can be the BIOS boot partition.");
            continue;
        }
        if (!partition.format && !canKeep(mountPoint))
            return format(tr("The partition for “{mount}” must be formatted."), {{"mount", mountPoint}});
        const std::string& fsType = partition.fsType;
        const bool fits = mountPoint == "/boot/efi" ? fsType == "vfat"
                : mountPoint == kMountSwap         ? fsType == "swap"
                                                   : isLinuxFileSystem(fsType);
        if (!fits && partition.format)
            return format(tr("“{type}” cannot be used for “{mount}”."), {{"type", fsType}, {"mount", mountPoint}});
        if (!fits && fsType.empty())
            return format(tr("The partition for “{mount}” holds no file system; format it to use it there."),
                          {{"mount", mountPoint}});
        if (!fits)
            return format(tr("The partition for “{mount}” holds “{type}”; format it to use it there."),
                          {{"mount", mountPoint}, {"type", fsType}});
    }

    if (!root)
        return format(tr("Choose a partition for the system: give one the mount point “{mount}”."), {{"mount", "/"}});
    if (root->size < kMinimumRootSize)
        return format(tr("The partition for “{mount}” needs at least {size} GB."),
                      {{"mount", "/"}, {"size", std::to_string(kMinimumRootSize / 1'000'000'000)}});
    if (uefi && !esp)
        return format(tr("Choose an EFI system partition: give one the mount point “{mount}”."),
                      {{"mount", "/boot/efi"}});
    if (esp && esp->size < kMinimumEspSize)
        return tr("The EFI system partition needs at least 32 MB.");
    if (!uefi && table() == "gpt" && !biosBoot)
        return tr("Add a 1 MB partition used as BIOS boot, for the boot loader.");
    return {};
}

// One rule with tilanux::recovery::assessLayout, which checks the mounted
// system: Timeshift snapshots and restores the subvolume @, so "/" must be
// @ on Btrfs, and only a Btrfs the installer formats is known to have it.
// A snapshot of @ must hold the whole system, so /boot, /usr, /var and /opt
// have no partitions of their own. Restoring must leave the home
// directories alone, so /home is a partition of its own or a subvolume
// beside @. A firmware partition (/boot/efi), /srv, /tmp and swap do not
// matter to it. Change both together.
RecoveryObstacle PartitionPlan::recoveryObstacle() const
{
    const auto planned = [this](std::string_view mountPoint) -> const PlannedPartition* {
        const auto found = std::find_if(m_partitions.begin(), m_partitions.end(),
                                        [mountPoint](const PlannedPartition& p) { return p.mountPoint == mountPoint; });
        return found == m_partitions.end() ? nullptr : &*found;
    };
    const PlannedPartition* root = planned("/");
    if (!root)
        return RecoveryObstacle::NoSystemPartition;
    if (root->fsType != "btrfs")
        return RecoveryObstacle::SystemNotBtrfs;
    if (!root->format)
        return RecoveryObstacle::SystemNotFormatted;
    const auto subvolumeAt = [root](std::string_view mountPoint) -> const BtrfsSubvolume* {
        const auto found = std::find_if(root->subvolumes.begin(), root->subvolumes.end(),
                                        [mountPoint](const BtrfsSubvolume& s) { return s.mountPoint == mountPoint; });
        return found == root->subvolumes.end() ? nullptr : &*found;
    };
    const BtrfsSubvolume* system = subvolumeAt("/");
    if (!system || system->name != kSystemSubvolume)
        return RecoveryObstacle::SystemNotInSubvolume;

    static constexpr std::pair<const char*, RecoveryObstacle> kSeparate[] = {
            {"/boot", RecoveryObstacle::SeparateBoot},
            {"/usr", RecoveryObstacle::SeparateUsr},
            {"/var", RecoveryObstacle::SeparateVar},
            {"/opt", RecoveryObstacle::SeparateOpt},
    };
    for (const auto& [mountPoint, obstacle] : kSeparate) {
        if (planned(mountPoint))
            return obstacle;
    }

    // Every subvolume but @ itself lies beside @ at the top level.
    const BtrfsSubvolume* home = subvolumeAt("/home");
    if (!planned("/home") && (!home || home->name == kSystemSubvolume))
        return RecoveryObstacle::HomeInsideSystem;
    return RecoveryObstacle::None;
}

std::vector<std::string> PartitionPlan::erasedPartitions() const
{
    std::vector<std::string> erased;
    const auto pathOf = [this](int number) {
        for (const ExistingPartition& partition : m_layout.partitions) {
            if (partition.number == number)
                return partition.path;
        }
        return std::string();
    };
    if (m_newTable) {
        for (const ExistingPartition& partition : m_layout.partitions)
            erased.push_back(partition.path);
    }
    for (const int number : m_deleted)
        erased.push_back(pathOf(number));
    for (const PlannedPartition& partition : m_partitions) {
        if (!partition.isNew() && partition.format)
            erased.push_back(partition.path);
    }
    return erased;
}

dbus::VariantMap PartitionPlan::toMap() const
{
    std::vector<int32_t> deleted(m_deleted.begin(), m_deleted.end());
    std::vector<dbus::VariantMap> partitions;
    for (const PlannedPartition& partition : m_partitions) {
        std::vector<dbus::VariantMap> subvolumes;
        for (const BtrfsSubvolume& subvolume : partition.subvolumes)
            subvolumes.push_back(subvolumeToMap(subvolume));
        partitions.push_back({
                {"number", dbus::Variant(int32_t(partition.number))},
                {"start", dbus::Variant(partition.start)},
                {"size", dbus::Variant(partition.size)},
                {"mountPoint", dbus::Variant(partition.mountPoint)},
                {"format", dbus::Variant(partition.format)},
                {"fsType", dbus::Variant(partition.fsType)},
                {"subvolumes", dbus::Variant(subvolumes)},
        });
    }
    return {
            {"newTable", dbus::Variant(m_newTable)},
            {"deleted", dbus::Variant(deleted)},
            {"partitions", dbus::Variant(partitions)},
    };
}

std::optional<PartitionPlan> PartitionPlan::fromMap(const dbus::VariantMap& map, DiskLayout layout)
{
    PartitionPlan plan(std::move(layout));
    const auto has = []<typename T>(const dbus::VariantMap& fields, const char* key, T) {
        const auto it = fields.find(key);
        return it != fields.end() && it->second.get<T>().has_value();
    };
    if (!has(map, "newTable", false) || !has(map, "deleted", std::vector<int32_t>{})
        || !has(map, "partitions", std::vector<dbus::VariantMap>{}))
        return std::nullopt;
    if (value<bool>(map, "newTable"))
        plan.clearTable();
    for (const int32_t number : value<std::vector<int32_t>>(map, "deleted")) {
        const auto found = std::find_if(plan.m_partitions.begin(), plan.m_partitions.end(),
                                        [number](const PlannedPartition& partition) { return partition.number == number; });
        if (number <= 0 || found == plan.m_partitions.end())
            return std::nullopt;
        plan.remove(size_t(found - plan.m_partitions.begin()));
    }

    const std::vector<dbus::VariantMap> entries = value<std::vector<dbus::VariantMap>>(map, "partitions");
    // The new partitions first, so that the indexes found for existing ones stay.
    for (const dbus::VariantMap& entry : entries) {
        if (!has(entry, "number", int32_t{}) || !has(entry, "start", uint64_t{}) || !has(entry, "size", uint64_t{})
            || !has(entry, "mountPoint", std::string{}) || !has(entry, "format", false)
            || !has(entry, "fsType", std::string{}) || !has(entry, "subvolumes", std::vector<dbus::VariantMap>{}))
            return std::nullopt;
        if (value<int32_t>(entry, "number") != 0)
            continue;
        const uint64_t start = value<uint64_t>(entry, "start");
        const uint64_t size = value<uint64_t>(entry, "size");
        if (!plan.add(start, size, value<std::string>(entry, "mountPoint"), value<std::string>(entry, "fsType")))
            return std::nullopt;
        const auto added = std::find_if(plan.m_partitions.begin(), plan.m_partitions.end(),
                                        [start](const PlannedPartition& partition) { return partition.start == start; });
        if (added == plan.m_partitions.end() || added->size != size || !added->isNew()
            || added->format != value<bool>(entry, "format") || added->fsType != value<std::string>(entry, "fsType"))
            return std::nullopt;
    }
    std::set<int> existing;
    for (const dbus::VariantMap& entry : entries) {
        const int32_t number = value<int32_t>(entry, "number");
        if (number == 0)
            continue;
        const auto found = std::find_if(plan.m_partitions.begin(), plan.m_partitions.end(),
                                        [number](const PlannedPartition& partition) { return partition.number == number; });
        if (found == plan.m_partitions.end() || found->start != value<uint64_t>(entry, "start")
            || found->size != value<uint64_t>(entry, "size"))
            return std::nullopt;
        plan.assign(size_t(found - plan.m_partitions.begin()), value<std::string>(entry, "mountPoint"),
                    value<bool>(entry, "format"), value<std::string>(entry, "fsType"));
        if (found->format != value<bool>(entry, "format") || found->fsType != value<std::string>(entry, "fsType")
            || !existing.insert(number).second)
            return std::nullopt;
    }
    size_t kept = 0;
    for (const PlannedPartition& partition : plan.m_partitions)
        kept += partition.isNew() ? 0 : 1;
    if (existing.size() != kept)
        return std::nullopt;

    // The subvolumes follow from the partitions; the ones sent must be those.
    for (const dbus::VariantMap& entry : entries) {
        const int32_t number = value<int32_t>(entry, "number");
        const uint64_t start = value<uint64_t>(entry, "start");
        const auto found = std::find_if(plan.m_partitions.begin(), plan.m_partitions.end(),
                                        [number, start](const PlannedPartition& partition) {
                                            return number != 0 ? partition.number == number
                                                               : partition.isNew() && partition.start == start;
                                        });
        const auto subvolumes = subvolumesFromMap(value<std::vector<dbus::VariantMap>>(entry, "subvolumes"));
        if (found == plan.m_partitions.end() || !subvolumes || *subvolumes != found->subvolumes)
            return std::nullopt;
    }
    return plan;
}

void PartitionPlan::sort()
{
    std::sort(m_partitions.begin(), m_partitions.end(),
              [](const PlannedPartition& a, const PlannedPartition& b) { return a.start < b.start; });
}

// Only a Btrfs the installer formats can be given subvolumes; a kept one
// is mounted as it is.
void PartitionPlan::describeSubvolumes()
{
    const bool separateHome = std::any_of(m_partitions.begin(), m_partitions.end(), [](const PlannedPartition& p) {
        return p.mountPoint == "/home";
    });
    for (PlannedPartition& partition : m_partitions) {
        partition.subvolumes.clear();
        if (partition.mountPoint != "/" || !partition.format || partition.fsType != "btrfs")
            continue;
        partition.subvolumes.push_back({kSystemSubvolume, "/"});
        if (!separateHome)
            partition.subvolumes.push_back({kHomeSubvolume, "/home"});
    }
}

std::string partitionType(const std::string& mountPoint)
{
    if (mountPoint == kMountBiosBoot)
        return kBiosBootType;
    if (mountPoint == "/boot/efi")
        return "U";
    if (mountPoint == kMountSwap)
        return "S";
    return "L";
}

} // namespace installer
