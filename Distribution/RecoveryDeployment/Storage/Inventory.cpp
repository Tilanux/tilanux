// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <bit>
#include <cctype>
#include <cstring>
#include <algorithm>
#include <blkid/blkid.h>
#include <charconv>
#include <fcntl.h>
#include <libfdisk/libfdisk.h>
#include <linux/fs.h>
#include <memory>
#include <set>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

namespace tilanux::storage {
namespace {
uint64_t number(const Path &file)
{
    const auto value = line(file);
    const auto end = value.data() + value.size();
    uint64_t n = 0;
    const auto result = std::from_chars(value.data(), end, n);
    require(result.ec == std::errc{} && result.ptr == end, "Invalid device attribute");
    return n;
}

std::string attribute(const Path &directory, const std::string &key)
{
    if (!fs::exists(directory / key))
        return {};
    auto value = line(directory / key);
    value.erase(value.find_last_not_of(" \t\r\n") + 1);
    require(value.size() <= 128 && std::all_of(value.begin(), value.end(), [](char c) {
        return c >= 32 && c <= 126;
    }), "Invalid device identity");
    return value;
}

std::string guid(const char *value)
{
    require(value && strlen(value) == 36, "Invalid GPT identifier");
    std::string id(value);
    for (size_t i = 0; i < id.size(); ++i) {
        const bool separator = i == 8 || i == 13 || i == 18 || i == 23;
        require(separator ? id[i] == '-' : isxdigit(static_cast<unsigned char>(id[i])), "Malformed GPT ID");
        id[i] = static_cast<char>(tolower(static_cast<unsigned char>(id[i])));
    }
    require(id != "00000000-0000-0000-0000-000000000000", "Null GPT identifier");
    return id;
}

} // namespace

Path node(const Disk &disk, unsigned part)
{
    return disk.node.string() + (isdigit(disk.node.string().back()) ? "p" : "") + std::to_string(part);
}

std::string device(const Handle &file)
{
    struct stat info {};
    require(!fstat(file.fd, &info) && S_ISBLK(info.st_mode), "Not a block device");
    return std::to_string(major(info.st_rdev)) + ":" + std::to_string(minor(info.st_rdev));
}

void sameDisk(const Disk &disk, const Handle &file)
{
    uint64_t generation = 0, bytes = 0;
    require(!ioctl(file.fd, BLKGETDISKSEQ, &generation) && generation == disk.generation
            && !ioctl(file.fd, BLKGETSIZE64, &bytes) && bytes == disk.geometry.bytes
            && device(file) == disk.device && fs::canonical(Path("/sys/block") / disk.node.filename()) == disk.topology,
            "Disk removed or replaced");
}

void samePartition(const Disk &disk, const Partition &part, const Handle &file)
{
    const auto sys = fs::canonical(Path("/sys/dev/block") / device(file));
    require(sys.parent_path() == disk.topology && number(sys / "partition") == part.number
            && number(sys / "start") == part.range.start / 512 && number(sys / "size") == part.range.bytes / 512
            && fs::is_empty(sys / "holders") && number(disk.topology / "diskseq") == disk.generation,
            "Partition changed or in use");
}

void identify(Partition &part, const Handle &file)
{
    std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)> probe(blkid_new_probe(), blkid_free_probe);
    require(probe && !blkid_probe_set_device(probe.get(), file.fd, 0, 0)
            && !blkid_probe_set_superblocks_flags(probe.get(), BLKID_SUBLKS_DEFAULT | BLKID_SUBLKS_VERSION),
            "Volume probe");
    const auto result = blkid_do_safeprobe(probe.get());
    require(result == 0 || result == 1, "Ambiguous or unreadable filesystem");
    if (result == 1)
        return;
    const char *value = nullptr;
    require(!blkid_probe_lookup_value(probe.get(), "TYPE", &value, nullptr) && value, "Unknown format");
    part.format = value;
    if (!blkid_probe_lookup_value(probe.get(), "UUID", &value, nullptr) && value)
        part.uuid = value;
    if (!blkid_probe_lookup_value(probe.get(), "VERSION", &value, nullptr) && value)
        part.version = value;
}

namespace {
using Table = std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)>;
Table table(const Handle &file, const Disk &disk, bool writable = false)
{
    Table context(fdisk_new_context(), fdisk_unref_context);
    require(context && !fdisk_disable_dialogs(context.get(), 1)
            && !fdisk_assign_device_by_fd(context.get(), file.fd, disk.node.c_str(), !writable)
            && fdisk_get_sector_size(context.get()) == disk.geometry.logical
            && fdisk_get_nsectors(context.get()) == disk.geometry.bytes / disk.geometry.logical, "Cannot read disk geometry");
    return context;
}

Disk snapshot(const Path &path)
{
    Disk disk{};
    disk.node = path;
    const Handle file(path, O_RDONLY);
    const auto sys = fs::canonical(Path("/sys/block") / path.filename());
    disk.topology = sys;
    disk.device = line(sys / "dev");
    disk.generation = number(sys / "diskseq");
    require(!ioctl(file.fd, BLKGETSIZE64, &disk.geometry.bytes) && !ioctl(file.fd, BLKSSZGET, &disk.geometry.logical)
            && !ioctl(file.fd, BLKPBSZGET, &disk.geometry.physical)
            && (disk.geometry.logical == 512 || disk.geometry.logical == 4096) && disk.geometry.physical >= disk.geometry.logical
            && std::has_single_bit(disk.geometry.physical) && disk.geometry.bytes >= 2 * MiB
            && disk.geometry.bytes % disk.geometry.logical == 0 && !number(sys / "alignment_offset")
            && fs::is_empty(sys / "slaves") && fs::is_empty(sys / "holders"),
            "Unsupported geometry or storage stack");
    sameDisk(disk, file);
    disk.model = attribute(sys, "device/model");
    disk.serial = attribute(sys, "serial");
    if (disk.serial.empty())
        disk.serial = attribute(sys, "device/serial");
    disk.wwn = attribute(sys, "wwid");
    if (disk.wwn.empty())
        disk.wwn = attribute(sys, "device/wwid");
    auto context = table(file, disk);
    auto *c = context.get();
    if (!fdisk_has_label(c)) {
        // No partition table is never inferred just from a failed probe.
        Partition whole{};
        identify(whole, file);
        require(!fdisk_get_collision(c) && whole.format.empty(), "Unsupported disk signature");
        return disk;
    }
    require(fdisk_is_label(c, GPT) && !fdisk_verify_disklabel(c)
            && !fdisk_label_is_changed(fdisk_get_label(c, nullptr)) && fdisk_get_npartitions(c) <= 128,
            "Requires an intact GPT");
    char *raw = nullptr;
    require(!fdisk_get_disklabel_id(c, &raw), "Missing GPT identity");
    std::unique_ptr<char, decltype(&free)> id(raw, free);
    disk.guid = guid(id.get());
    for (size_t i = 0; i < fdisk_get_npartitions(c); ++i) {
        const int used = fdisk_is_partition_used(c, i);
        require(used >= 0, "Cannot read GPT entry");
        if (!used)
            continue;
        fdisk_partition *entry = nullptr;
        require(!fdisk_get_partition(c, i, &entry) && entry, "Invalid GPT partition");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(entry, fdisk_unref_partition);
        const auto sector = disk.geometry.logical;
        const auto start = fdisk_partition_get_start(entry);
        const auto length = fdisk_partition_get_size(entry);
        require(start && length && start < disk.geometry.bytes / sector && length <= disk.geometry.bytes / sector - start,
                "Partition out of range");
        const auto *type = fdisk_partition_get_type(entry);
        require(type, "Missing partition type");
        const auto *attrs = fdisk_partition_get_attrs(entry);
        Partition part{static_cast<unsigned>(i + 1), guid(fdisk_parttype_get_string(type)),
                       guid(fdisk_partition_get_uuid(entry)), {start * sector, length * sector},
                       attrs ? attrs : "", {}, {}, {}};
        Handle volume(node(disk, part.number), O_RDONLY);
        samePartition(disk, part, volume);
        identify(part, volume);
        disk.parts.push_back(std::move(part));
    }
    return disk;
}

} // namespace

std::vector<Disk> inventory()
{
    std::vector<Disk> disks;
    std::set<std::string> ids;
    for (const auto &entry : fs::directory_iterator("/sys/block")) {
        const auto name = entry.path().filename().string();
        if (!(name.starts_with("sd") || name.starts_with("vd") || name.starts_with("nvme")
              || name.starts_with("mmcblk")) || number(entry.path() / "size") == 0)
            continue;
        if (!fs::exists(entry.path() / "queue"))
            continue;
        const auto path = Path("/dev") / name;
        // A hybrid ISO can have overlapping optical/GPT views. Exclude only
        // the actual whole device pinned by the read-only source mount.
        struct stat mounted{}, block{};
        if (!stat("/run/initramfs/tilanux", &mounted) && !stat(path.c_str(), &block)
            && S_ISBLK(block.st_mode) && mounted.st_dev == block.st_rdev)
            continue;
        auto disk = snapshot(path);
        const auto unique = [&](const std::string &value) {
            require(value.empty() || ids.insert(value).second, "Duplicate disk or volume identity");
        };
        unique(disk.guid);
        unique(disk.wwn);
        for (const auto &part : disk.parts) {
            unique(part.guid);
            unique(part.uuid);
        }
        disks.push_back(std::move(disk));
    }
    return disks;
}

ResolvedLayout resolve(const std::vector<Disk> &disks, const Association &expected, const Footprint &input)
{
    const auto layout = resolveInstalled(disks, expected);
    validateLayout(layout.disk().geometry, {layout[Role::Esp].range, layout[Role::System].range,
                   layout[Role::Data].range, layout[Role::Recovery].range}, input);
    return layout;
}

ResolvedLayout resolveInstalled(const std::vector<Disk> &disks, const Association &expected)
{
    const Disk *disk = nullptr;
    require(!expected.disk.empty(), "Missing disk association");
    for (const auto &candidate : disks) {
        if (candidate.guid == expected.disk) {
            require(!disk, "Duplicate disk identity");
            disk = &candidate;
        }
    }
    require(disk, "Associated disk missing");
    ResolvedLayout layout;
    layout.source = *disk;
    auto &result = layout.selected;
    for (const auto role : roles) {
        const auto index = static_cast<size_t>(role);
        const auto &id = expected.volumes[index];
        auto &found = result[index];
        require(!id.partition.empty() && !id.filesystem.empty(), "Incomplete role association");
        for (const auto &candidate : disks) {
            for (const auto &part : candidate.parts) {
                if (part.guid != id.partition && part.uuid != id.filesystem)
                    continue;
                require(&candidate == disk && part.guid == id.partition && part.uuid == id.filesystem
                        && !found.number && part.number, "Ambiguous or substituted role");
                require(part.type == (role == Role::Esp ? espType : linuxType)
                        && part.format == (role == Role::Esp ? "vfat" : "ext4")
                        && (role != Role::Esp || part.version == "FAT32"), "Wrong role type");
                found = part;
            }
        }
        require(found.number, "Missing associated role");
    }
    validateVolumes(disk->geometry, {result[0].range, result[1].range, result[2].range, result[3].range},
                    {GiB, 32 * GiB, 8 * GiB, 4 * GiB});
    return layout;
}

FreshTarget::FreshTarget(const Disk &destination, const Disk &medium)
    : target(destination), source(medium), origin(source.node, O_RDONLY),
      device(target.node, O_RDONLY | O_EXCL)
{
    require(!flock(device.fd, LOCK_EX | LOCK_NB), "Target already reserved");
    verify();
}

void FreshTarget::verify() const
{
    sameDisk(source, origin);
    sameDisk(target, device);
    require(target.device != source.device && target.topology != source.topology, "Protected source disk");
    const auto disks = inventory();
    require(std::find(disks.begin(), disks.end(), target) != disks.end()
            && std::find(disks.begin(), disks.end(), source) != disks.end(), "Stale disk inventory");
    require(!number(target.topology / "ro"), "Read-only target");
    for (const auto &part : target.parts) {
        require(part.type != "ca7d7ccb-63ed-4c53-861c-1742536059cc"
                && part.type != "5808c8aa-7e8f-42e0-85d2-e1e90434cfb3"
                && part.type != "e6d6d379-f507-44c2-a23c-238f2a3df928"
                && part.type != "a19d880f-05fc-4d3b-a006-743f0f84911e"
                && !part.format.starts_with("crypto") && !part.format.ends_with("_member")
                && part.format != "BitLocker", "Unsupported storage stack");
    }
}

std::array<Partition, 4> FreshTarget::plan(Extent region, const Footprint &input, Capacity overhead) const
{
    verify();
    auto context = table(device, target);
    auto result = stageTable(context.get(), target.geometry, region, input, overhead);
    verify();
    return result;
}

void createRoles(const Disk &disk, Extent region, const Footprint &input, Capacity overhead,
                 const std::array<Partition, 4> &confirmed)
{
    Handle file(disk.node, O_RDWR | O_EXCL);
    sameDisk(disk, file);
    require(snapshot(disk.node) == disk && !number(disk.topology / "ro"), "Changed or read-only target");
    auto context = table(file, disk, true);
    auto *c = context.get();
    stageTable(c, disk.geometry, region, input, overhead, &confirmed);
    sameDisk(disk, file);
    require(!fdisk_write_disklabel(c) && !fsync(file.fd) && !fdisk_reread_partition_table(c),
            "GPT write incomplete. Inspect the disk before retrying.");
}
} // namespace tilanux::storage
