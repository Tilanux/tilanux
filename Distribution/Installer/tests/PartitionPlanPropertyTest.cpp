// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Property-based checks for the installer's storage plan, mapping one-to-one
// to the design's correctness properties:
//   Property 1  Stale installation plan never targets a changed disk.
//   Property 2  Automatic plan geometry.
//   Property 3  Plan validity invariant.
//   Property 4  Partition plan round trip.
//   Property 5  Mount ordering and completeness.
// Each property states its rule from the design independently of the code
// under test. RapidCheck runs at least 100 generated cases per property (its
// default).

// gtest first: rapidcheck/gtest.h expands gtest's FAIL() and names ::testing::
// at its own definition point.
#include <gtest/gtest.h>

#include <rapidcheck/gtest.h>

#include "DiskLayoutReading.h"
#include "PartitionCreation.h"
#include "TargetConfiguration.h"
#include "TargetMounts.h"
#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace installer;
namespace dbus = tilanux::base::dbus;

namespace {

constexpr uint64_t kGiB = 1024 * kMiB;
// The largest disk generated: 16 TB.
constexpr uint64_t kLargestDisk = 16'000'000'000'000;

const std::string kEspType = "c12a7328-f81f-11d2-ba4b-00a0c93ec93b";
const std::string kLinuxType = "0fc63daf-8483-4772-8e79-3d69d8477de4";
const std::string kWindowsType = "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7";

bool isLinuxFileSystem(const std::string& fsType)
{
    return fsType == "ext4" || fsType == "btrfs" || fsType == "xfs";
}

// A disk of at least `minimumBytes`, in whole sectors, with a table or none
// and up to four existing partitions packed into its first half, so the
// second half is free. Partitions may start off a MiB boundary, as old
// tables' do.
DiskLayout generatedLayout(uint64_t minimumBytes)
{
    DiskLayout layout;
    layout.disk = "/dev/vda";
    layout.sectorSize = *rc::gen::element(uint64_t(512), uint64_t(4096));
    const uint64_t firstSectors = (minimumBytes + layout.sectorSize - 1) / layout.sectorSize;
    layout.size = *rc::gen::inRange<uint64_t>(firstSectors, kLargestDisk / layout.sectorSize) * layout.sectorSize;
    layout.table = *rc::gen::element<std::string>("gpt", "gpt", "dos", "");
    layout.snapshot = "reviewed";
    layout.sequence = 1;
    if (layout.table.empty())
        return layout;

    const uint64_t half = layout.size / 2;
    const int count = *rc::gen::inRange(0, 5);
    uint64_t cursor = kMiB;
    for (int i = 0; i < count; ++i) {
        const uint64_t gap = *rc::gen::inRange<uint64_t>(0, 4096) * kMiB
                + *rc::gen::inRange<uint64_t>(0, 8) * layout.sectorSize;
        const uint64_t size = *rc::gen::inRange<uint64_t>(1, half / 8 / kMiB) * kMiB;
        const uint64_t start = cursor + gap;
        if (start + size > half)
            break;
        const int number = i + 1;
        layout.partitions.push_back({number, "/dev/vda" + std::to_string(number), start, size,
                                     *rc::gen::element(kEspType, partitionType(kMountBiosBoot), kLinuxType,
                                                       kWindowsType),
                                     *rc::gen::element<std::string>("", "vfat", "ext4", "btrfs", "ntfs", "swap"),
                                     ""});
        cursor = start + size;
    }
    return layout;
}

// The first free region of at least `size`; empty when there is none.
std::optional<PartitionPlan::Region> regionOfAtLeast(const PartitionPlan& plan, uint64_t size)
{
    for (const PartitionPlan::Region& region : plan.freeRegions()) {
        if (region.size >= size)
            return region;
    }
    return std::nullopt;
}

std::optional<PartitionPlan::Region> largestRegion(const PartitionPlan& plan)
{
    std::optional<PartitionPlan::Region> largest;
    for (const PartitionPlan::Region& region : plan.freeRegions()) {
        if (!largest || region.size > largest->size)
            largest = region;
    }
    return largest;
}

// A plan made as a person makes one on the partition page, and one the
// installer accepts: existing partitions deleted, left alone or given a use;
// an EFI system or BIOS boot partition where the firmware needs it; a system
// partition of at least the minimum size; and further partitions in the free
// space. Discarded when the generated disk leaves no room for that.
PartitionPlan manualPlan(bool uefi)
{
    PartitionPlan plan(generatedLayout(32 * kGiB));
    if (plan.table().empty() || *rc::gen::inRange(0, 4) == 0)
        plan.clearTable();

    std::vector<std::string> unused {"/home", "/var", "/boot", "/opt", "/srv", "/tmp", kMountSwap};
    const auto takeMountPoint = [&unused] {
        const size_t index = *rc::gen::inRange<size_t>(0, unused.size());
        std::string mountPoint = unused[index];
        unused.erase(unused.begin() + long(index));
        return mountPoint;
    };
    const auto fileSystemFor = [](const std::string& mountPoint) {
        return mountPoint == kMountSwap ? std::string("swap") : *rc::gen::element<std::string>("ext4", "btrfs", "xfs");
    };

    bool haveEsp = false;
    bool haveBiosBoot = false;
    for (size_t i = 0; i < plan.partitions().size();) {
        const PlannedPartition existing = plan.partitions()[i];
        const int choice = *rc::gen::inRange(0, 4);
        if (choice == 0) {
            RC_ASSERT(plan.remove(i));
            continue;
        }
        if (!uefi && plan.table() == "gpt" && !haveBiosBoot && existing.type == partitionType(kMountBiosBoot)
            && choice != 3) {
            // Whatever the editor says about formatting it, a BIOS boot
            // partition holds no file system.
            RC_ASSERT(plan.assign(i, kMountBiosBoot, *rc::gen::arbitrary<bool>(),
                                  *rc::gen::element<std::string>("", "ext4", "vfat")));
            haveBiosBoot = true;
        } else if (uefi && !haveEsp && choice == 1 && existing.size >= kMinimumEspSize) {
            const bool format = existing.existingFsType != "vfat" || *rc::gen::arbitrary<bool>();
            RC_ASSERT(plan.assign(i, "/boot/efi", format, "vfat"));
            haveEsp = true;
        } else if (choice == 2 && !unused.empty()) {
            const std::string mountPoint = takeMountPoint();
            const bool keepable = (mountPoint == "/home" && isLinuxFileSystem(existing.existingFsType))
                    || (mountPoint == kMountSwap && existing.existingFsType == "swap");
            const bool format = !keepable || *rc::gen::arbitrary<bool>();
            RC_ASSERT(plan.assign(i, mountPoint, format, fileSystemFor(mountPoint)));
        }
        ++i;
    }

    if (uefi && !haveEsp) {
        const auto region = regionOfAtLeast(plan, kEspSize);
        RC_PRE(region.has_value());
        RC_ASSERT(plan.add(region->start, kEspSize, "/boot/efi", "vfat"));
    }
    if (!uefi && plan.table() == "gpt" && !haveBiosBoot) {
        const auto region = regionOfAtLeast(plan, kMiB);
        RC_PRE(region.has_value());
        RC_ASSERT(plan.add(region->start, kMiB, kMountBiosBoot, {}));
    }
    const auto rootRegion = largestRegion(plan);
    RC_PRE(rootRegion && rootRegion->size >= kMinimumRootSize + kMiB);
    const uint64_t rootSize
            = *rc::gen::inRange<uint64_t>(kMinimumRootSize / kMiB + 1, rootRegion->size / kMiB + 1) * kMiB;
    RC_ASSERT(plan.add(rootRegion->start, rootSize, "/", *rc::gen::element<std::string>("btrfs", "btrfs", "ext4", "xfs")));

    if (plan.table() == "gpt") {
        const int extras = *rc::gen::inRange(0, 4);
        for (int i = 0; i < extras && !unused.empty(); ++i) {
            const std::vector<PartitionPlan::Region> regions = plan.freeRegions();
            if (regions.empty())
                break;
            const PartitionPlan::Region region = regions[*rc::gen::inRange<size_t>(0, regions.size())];
            const uint64_t size = *rc::gen::inRange<uint64_t>(1, region.size / kMiB + 1) * kMiB;
            const std::string mountPoint = takeMountPoint();
            RC_ASSERT(plan.add(region.start, size, mountPoint, fileSystemFor(mountPoint)));
        }
    }
    RC_PRE(plan.problem(uefi).empty());
    return plan;
}

// A plan the installer accepts: the automatic one, or one made by hand.
PartitionPlan reviewedPlan(bool uefi)
{
    if (*rc::gen::arbitrary<bool>()) {
        PartitionPlan plan = PartitionPlan::eraseDisk(generatedLayout(kMinimumDiskSize), uefi);
        RC_ASSERT(plan.problem(uefi).empty());
        return plan;
    }
    return manualPlan(uefi);
}

// Everything a plan says, for comparing two plans and showing a difference.
std::string describe(const PartitionPlan& plan)
{
    std::ostringstream text;
    text << "table=" << plan.table() << " new=" << plan.hasNewTable() << " deleted=";
    for (const int number : plan.deleted())
        text << number << ',';
    for (const PlannedPartition& partition : plan.partitions()) {
        text << "\n  #" << partition.number << ' ' << partition.start << '+' << partition.size << " mount="
             << partition.mountPoint << " format=" << partition.format << " fs=" << partition.fsType
             << " path=" << partition.path << " label=" << partition.label << " existing=" << partition.existingFsType
             << " type=" << partition.type << " subvolumes=";
        for (const BtrfsSubvolume& subvolume : partition.subvolumes)
            text << subvolume.name << ':' << subvolume.mountPoint << ',';
    }
    return text.str();
}

// Whether `child` is a directory inside the directory `parent`.
bool isInside(std::string_view child, std::string_view parent)
{
    if (parent == "/")
        return child.size() > 1 && child.front() == '/';
    return child.size() > parent.size() && child.substr(0, parent.size()) == parent && child[parent.size()] == '/';
}

// A disk as the kernel generation, lsblk and sfdisk report it.
struct ReportedDisk
{
    uint64_t sequence = 1;
    uint64_t sectorSize = 512;
    uint64_t sectors = 0;
    struct Partition
    {
        uint64_t start = 0;
        uint64_t sectors = 0;
        std::string fsType;
        std::string uuid;
    };
    std::vector<Partition> partitions;
};

std::string inventoryOf(const ReportedDisk& disk)
{
    std::string json = R"({"blockdevices":[{"path":"/dev/vda","size":)" + std::to_string(disk.sectors * disk.sectorSize)
            + R"(,"log-sec":)" + std::to_string(disk.sectorSize) + R"(,"pttype":"gpt"})";
    for (size_t i = 0; i < disk.partitions.size(); ++i) {
        json += R"(,{"path":"/dev/vda)" + std::to_string(i + 1) + R"(","fstype":")" + disk.partitions[i].fsType
                + R"(","uuid":")" + disk.partitions[i].uuid + R"("})";
    }
    return json + "]}";
}

std::string tableOf(const ReportedDisk& disk)
{
    std::string json = R"({"partitiontable":{"device":"/dev/vda","label":"gpt","sectorsize":)"
            + std::to_string(disk.sectorSize) + R"(,"partitions":[)";
    for (size_t i = 0; i < disk.partitions.size(); ++i) {
        if (i)
            json += ',';
        json += R"({"node":"/dev/vda)" + std::to_string(i + 1) + R"(","start":)"
                + std::to_string(disk.partitions[i].start) + R"(,"size":)" + std::to_string(disk.partitions[i].sectors)
                + R"(,"type":"L"})";
    }
    return json + "]}}";
}

std::optional<DiskLayout> snapshotOf(const ReportedDisk& disk)
{
    return diskSnapshot("/dev/vda", disk.sequence, inventoryOf(disk), tableOf(disk));
}

enum class DiskChange { None, Sequence, Size, PartitionSize, FileSystem };

} // namespace

// Property 1: the destination is confirmed exactly when the disk read before
// the first write is the one reviewed. A new kernel device generation (the
// disk replaced or its table re-read), another size, or other partitions or
// file systems refuse it; the same disk is accepted. A disk that cannot be
// read, or a plan never reviewed, is refused.
// Validates: Requirements 9.1, 9.3
RC_GTEST_PROP(PartitionPlanProperties, StaleDestinationIsRefused, ())
{
    ReportedDisk reviewed;
    reviewed.sequence = *rc::gen::inRange<uint64_t>(1, 1'000'000'000);
    reviewed.sectorSize = *rc::gen::element(uint64_t(512), uint64_t(4096));
    const uint64_t sectorsPerMiB = kMiB / reviewed.sectorSize;
    reviewed.sectors = *rc::gen::inRange<uint64_t>(16 * 1024, 4 * 1024 * 1024) * sectorsPerMiB;
    uint64_t cursor = sectorsPerMiB;
    const int count = *rc::gen::inRange(0, 5);
    for (int i = 0; i < count; ++i) {
        const uint64_t sectors = *rc::gen::inRange<uint64_t>(1, 4096) * sectorsPerMiB;
        if (cursor + sectors > reviewed.sectors - sectorsPerMiB)
            break;
        reviewed.partitions.push_back({cursor, sectors, *rc::gen::element<std::string>("ext4", "vfat", "btrfs"),
                                       "uuid-" + std::to_string(i)});
        cursor += sectors;
    }

    std::vector<DiskChange> changes {DiskChange::None, DiskChange::Sequence, DiskChange::Size};
    if (!reviewed.partitions.empty())
        changes.insert(changes.end(), {DiskChange::PartitionSize, DiskChange::FileSystem});
    // By index: RapidCheck shows an index in a counter-example.
    const DiskChange change = changes[*rc::gen::inRange<size_t>(0, changes.size())];
    ReportedDisk current = reviewed;
    switch (change) {
    case DiskChange::None:
        break;
    case DiskChange::Sequence:
        current.sequence += *rc::gen::inRange<uint64_t>(1, 1000);
        break;
    case DiskChange::Size:
        current.sectors += *rc::gen::inRange<uint64_t>(1, 1'000'000);
        break;
    case DiskChange::PartitionSize: {
        ReportedDisk::Partition& partition
                = current.partitions[*rc::gen::inRange<size_t>(0, current.partitions.size())];
        partition.sectors -= *rc::gen::inRange<uint64_t>(1, partition.sectors);
        break;
    }
    case DiskChange::FileSystem: {
        ReportedDisk::Partition& partition
                = current.partitions[*rc::gen::inRange<size_t>(0, current.partitions.size())];
        if (*rc::gen::arbitrary<bool>())
            partition.uuid += "-new";
        else
            partition.fsType = partition.fsType == "ext4" ? "xfs" : "ext4";
        break;
    }
    }

    const std::optional<DiskLayout> reviewedLayout = snapshotOf(reviewed);
    const std::optional<DiskLayout> currentLayout = snapshotOf(current);
    RC_ASSERT(reviewedLayout.has_value());
    RC_ASSERT(currentLayout.has_value());
    RC_ASSERT(isReviewedLayout(*reviewedLayout, currentLayout) == (change == DiskChange::None));

    RC_ASSERT(!isReviewedLayout(*reviewedLayout, std::nullopt));
    DiskLayout unreviewed = *reviewedLayout;
    unreviewed.snapshot.clear();
    RC_ASSERT(!isReviewedLayout(unreviewed, unreviewed));
}

// Property 2: on any disk of at least the minimum size, the automatic plan is
// a new GPT table with, on UEFI, a 512 MiB EFI system partition at the front
// and, on BIOS, a 1 MiB BIOS boot partition, then one Btrfs system partition
// over the rest with @ and @home; on whole MiBs, apart, within the disk, and
// with no swap partition.
// Validates: Requirements 11.1, 11.2, 11.4
RC_GTEST_PROP(PartitionPlanProperties, AutomaticPlanGeometry, (bool uefi))
{
    const DiskLayout layout = generatedLayout(kMinimumDiskSize);
    const PartitionPlan plan = PartitionPlan::eraseDisk(layout, uefi);

    RC_ASSERT(plan.hasNewTable());
    RC_ASSERT(plan.table() == "gpt");
    RC_ASSERT(plan.partitions().size() == 2u);
    const PlannedPartition& boot = plan.partitions()[0];
    const PlannedPartition& root = plan.partitions()[1];

    RC_ASSERT(boot.isNew());
    RC_ASSERT(boot.start == kMiB);
    if (uefi) {
        RC_ASSERT(boot.size == kEspSize);
        RC_ASSERT(boot.mountPoint == "/boot/efi");
        RC_ASSERT(boot.fsType == "vfat");
        RC_ASSERT(boot.format);
    } else {
        RC_ASSERT(boot.size == kMiB);
        RC_ASSERT(boot.mountPoint == std::string(kMountBiosBoot));
        RC_ASSERT(boot.fsType.empty());
    }

    // The rest: from the end of the first partition to the last whole MiB
    // before the backup GPT, which takes the disk's last MiB.
    RC_ASSERT(root.isNew());
    RC_ASSERT(root.start == boot.start + boot.size);
    RC_ASSERT(root.start + root.size == (layout.size - kMiB) / kMiB * kMiB);
    RC_ASSERT(root.mountPoint == "/");
    RC_ASSERT(root.fsType == "btrfs");
    RC_ASSERT(root.format);
    RC_ASSERT(root.subvolumes
              == (std::vector<BtrfsSubvolume> {{kSystemSubvolume, "/"}, {kHomeSubvolume, "/home"}}));

    for (const PlannedPartition& partition : plan.partitions()) {
        RC_ASSERT(partition.start % kMiB == 0u);
        RC_ASSERT(partition.size % kMiB == 0u);
        RC_ASSERT(partition.size > 0u);
        RC_ASSERT(partition.start + partition.size <= layout.size);
        RC_ASSERT(partition.mountPoint != std::string(kMountSwap));
        RC_ASSERT(partition.fsType != "swap");
    }
    RC_ASSERT(boot.start + boot.size <= root.start);
}

// Property 3, accepted side: every automatic plan has no problem.
// Validates: Requirements 11.1, 11.2
RC_GTEST_PROP(PartitionPlanProperties, AutomaticPlanHasNoProblem, (bool uefi))
{
    const PartitionPlan plan = PartitionPlan::eraseDisk(generatedLayout(kMinimumDiskSize), uefi);
    RC_ASSERT(plan.problem(uefi).empty());
}

// Property 3, refused side: an automatic plan changed to overlap, to leave
// whole MiBs or to reach past the disk is never accepted. The plan's own
// editing keeps every new partition aligned and apart, so such a plan can
// only arrive as a request; the service makes it again on the disk
// (fromMap) and then checks it (problem), and the two together must refuse
// it. An existing partition reaching past the disk is a problem of the plan
// itself.
// Validates: Requirements 11.1, 11.2
RC_GTEST_PROP(PartitionPlanProperties, BrokenPlanIsRefused, (bool uefi))
{
    const DiskLayout layout = generatedLayout(kMinimumDiskSize);
    const PartitionPlan plan = PartitionPlan::eraseDisk(layout, uefi);
    dbus::VariantMap map = plan.toMap();
    auto entries = map.at("partitions").value<std::vector<dbus::VariantMap>>();
    RC_ASSERT(entries.size() == 2u);
    const uint64_t bootStart = entries[0].at("start").value<uint64_t>();
    const uint64_t bootSize = entries[0].at("size").value<uint64_t>();
    const size_t index = *rc::gen::inRange<size_t>(0, 2);
    dbus::VariantMap& entry = entries[index];
    const uint64_t start = entry.at("start").value<uint64_t>();
    const uint64_t size = entry.at("size").value<uint64_t>();

    switch (*rc::gen::inRange(0, 5)) {
    case 0: // The system partition starts inside the first one.
        entries[1]["start"] = dbus::Variant(bootStart + *rc::gen::inRange<uint64_t>(0, bootSize / kMiB) * kMiB);
        break;
    case 1: // Off a MiB boundary at its start.
        entry["start"] = dbus::Variant(start + *rc::gen::inRange<uint64_t>(1, kMiB));
        break;
    case 2: // Off a MiB boundary at its end.
        entry["size"] = dbus::Variant(size + *rc::gen::inRange<uint64_t>(1, kMiB));
        break;
    case 3: // Past the end of the usable space.
        entry["size"] = dbus::Variant(size + *rc::gen::inRange<uint64_t>(1, 1024) * kMiB);
        break;
    default: // Beyond the disk.
        entry["start"] = dbus::Variant(layout.size + *rc::gen::inRange<uint64_t>(0, 1024) * kMiB);
        break;
    }
    map["partitions"] = dbus::Variant(entries);
    const std::optional<PartitionPlan> received = PartitionPlan::fromMap(map, layout);
    RC_ASSERT(!received || !received->problem(uefi).empty());

    // A disk now smaller than one of its partitions.
    DiskLayout shrunk = generatedLayout(kMinimumDiskSize);
    if (!shrunk.partitions.empty()) {
        const ExistingPartition& last = shrunk.partitions.back();
        shrunk.size = *rc::gen::inRange<uint64_t>(last.start + 1, last.start + last.size);
        RC_ASSERT(!PartitionPlan(shrunk).problem(uefi).empty());
    }
}

// Property 4: any plan the installer accepts, sent as toMap() and made again
// on the same disk with fromMap(), is the same plan: the same table,
// deletions, partitions, mount points, file systems, formatting and
// subvolumes.
// Validates: Requirements 8.3, 11.6
RC_GTEST_PROP(PartitionPlanProperties, PlanRoundTrip, (bool uefi))
{
    const PartitionPlan plan = reviewedPlan(uefi);
    const std::optional<PartitionPlan> received = PartitionPlan::fromMap(plan.toMap(), plan.layout());
    RC_ASSERT(received.has_value());
    RC_ASSERT(describe(*received) == describe(plan));
    RC_ASSERT(received->problem(uefi).empty());
}

// Property 5, order: for any set of the mount points a plan can have, "/" is
// mounted first, every directory after the one it is inside, and each mount
// exactly once.
// Validates: Requirements 10.2
RC_GTEST_PROP(PartitionPlanProperties, MountOrder, ())
{
    std::vector<std::string> candidates;
    for (const std::string& mountPoint : mountPoints()) {
        // A BIOS boot partition is never mounted.
        if (mountPoint != kMountBiosBoot)
            candidates.push_back(mountPoint);
    }
    std::vector<std::string> planned;
    for (const std::string& mountPoint : candidates) {
        if (*rc::gen::arbitrary<bool>())
            planned.push_back(mountPoint);
    }
    // In any order the plan lists them.
    for (size_t i = planned.size(); i > 1; --i)
        std::swap(planned[i - 1], planned[*rc::gen::inRange<size_t>(0, i)]);

    const std::vector<size_t> order = mountOrder(planned);
    std::vector<size_t> sorted = order;
    std::sort(sorted.begin(), sorted.end());
    std::vector<size_t> every(planned.size());
    for (size_t i = 0; i < every.size(); ++i)
        every[i] = i;
    RC_ASSERT(sorted == every);

    const bool hasRoot = std::find(planned.begin(), planned.end(), "/") != planned.end();
    if (hasRoot)
        RC_ASSERT(planned[order.front()] == "/");
    for (size_t later = 0; later < order.size(); ++later) {
        for (size_t earlier = later + 1; earlier < order.size(); ++earlier)
            RC_ASSERT(!isInside(planned[order[later]], planned[order[earlier]]));
    }
}

// Property 5, fstab: the installed system's fstab for an accepted plan has
// one entry per planned file system, by UUID, and one per Btrfs subvolume by
// name, each a parent before its children; the BIOS boot partition and
// partitions without a use have none.
// Validates: Requirements 10.2
RC_GTEST_PROP(PartitionPlanProperties, FstabIsComplete, (bool uefi))
{
    const PartitionPlan plan = reviewedPlan(uefi);

    // The partitions as the installer finds them after writing the table,
    // each a device with a UUID of its own, and the entries the plan asks for.
    std::vector<TargetPartition> partitions;
    std::vector<std::string> uuids;
    std::vector<std::string> expected;
    for (const PlannedPartition& partition : plan.partitions()) {
        if (partition.mountPoint.empty() || partition.mountPoint == kMountBiosBoot)
            continue;
        const std::string device = "/dev/vda" + std::to_string(partitions.size() + 1);
        const std::string uuid = "uuid-" + std::to_string(partitions.size() + 1);
        partitions.push_back({device, partition.mountPoint, partition.fsType, partition.format, partition.subvolumes});
        uuids.push_back(uuid);
        const auto entry = [&uuid, &partition](const std::string& mountPoint, const std::string& subvolume) {
            return "UUID=" + uuid + ' ' + (mountPoint == kMountSwap ? std::string("none") : mountPoint) + ' '
                    + partition.fsType + " subvol=" + subvolume;
        };
        if (partition.subvolumes.empty())
            expected.push_back(entry(partition.mountPoint, ""));
        for (const BtrfsSubvolume& subvolume : partition.subvolumes)
            expected.push_back(entry(subvolume.mountPoint, subvolume.name));
    }

    // As the configuration stage writes it.
    std::vector<FileSystemMount> mounts;
    for (const TargetFileSystem& fileSystem : targetFileSystems(partitions)) {
        const size_t index = size_t(std::stoul(fileSystem.device.substr(std::string_view("/dev/vda").size())) - 1);
        mounts.push_back({uuids.at(index), fileSystem.mountPoint, fileSystem.fsType, fileSystem.subvolume});
    }
    const std::string text = fstab(mounts);

    std::vector<std::string> found;
    std::vector<std::string> directories;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.empty() || line.front() == '#')
            continue;
        std::istringstream fields(line);
        std::string device, mountPoint, type, options, dump, pass, extra;
        RC_ASSERT(static_cast<bool>(fields >> device >> mountPoint >> type >> options >> dump >> pass));
        RC_ASSERT(!(fields >> extra));
        std::string subvolume;
        std::istringstream optionList(options);
        std::string option;
        while (std::getline(optionList, option, ',')) {
            if (option.rfind("subvol=", 0) == 0) {
                RC_ASSERT(subvolume.empty());
                subvolume = option.substr(std::string_view("subvol=").size());
            }
        }
        found.push_back(device + ' ' + mountPoint + ' ' + type + " subvol=" + subvolume);
        if (mountPoint != "none")
            directories.push_back(mountPoint);
    }
    std::sort(expected.begin(), expected.end());
    std::sort(found.begin(), found.end());
    RC_ASSERT(found == expected);

    // "/" heads the fstab, and no directory comes before the one it is in.
    RC_ASSERT(!directories.empty());
    RC_ASSERT(directories.front() == "/");
    for (size_t later = 0; later < directories.size(); ++later) {
        for (size_t earlier = later + 1; earlier < directories.size(); ++earlier)
            RC_ASSERT(!isInside(directories[later], directories[earlier]));
    }
}
