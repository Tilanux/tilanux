// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <libfdisk/libfdisk.h>
#include <memory>
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>
#include <strings.h>

namespace tilanux::storage {
namespace {
void verifyBlank(int fd, uint64_t bytes)
{
    struct stat info {};
    require(!fstat(fd, &info) && bytes <= INT64_MAX, "Cannot inspect blank medium");
    std::vector<unsigned char> buffer(MiB);
    uint64_t offset = 0;
    while (offset < bytes) {
        if (S_ISREG(info.st_mode)) {
            // Sparse files are used only by the disposable firmware fixtures.
            require(static_cast<uint64_t>(info.st_size) == bytes, "Truncated disk");
            const auto next = lseek(fd, static_cast<off_t>(offset), SEEK_DATA);
            if (next == -1 && errno == ENXIO)
                break;
            require(next >= 0, "Cannot inspect disk extent");
            offset = static_cast<uint64_t>(next);
        }
        const auto count = std::min<uint64_t>(buffer.size(), bytes - offset);
        const auto n = pread(fd, buffer.data(), count, static_cast<off_t>(offset));
        require(n > 0 && static_cast<size_t>(n) == count
                && std::all_of(buffer.begin(), buffer.begin() + n, [](auto b) { return b == 0; }),
                "Disk is unreadable or contains unrecognized data");
        offset += count;
    }
}
} // namespace

std::array<Partition, 4> stageTable(fdisk_context *c, const Geometry &disk, Extent region,
                                    const Footprint &input, Capacity overhead, const std::array<Partition, 4> *expected)
{
    require(c && (disk.logical == 512 || disk.logical == 4096)
            && fdisk_get_sector_size(c) == disk.logical && fdisk_get_physector_size(c) == disk.physical
            && fdisk_get_nsectors(c) == disk.bytes / disk.logical && !fdisk_get_alignment_offset(c),
            "Changed disk geometry");
    if (!fdisk_has_label(c)) {
        require(!fdisk_get_collision(c), "Unknown storage signature");
        verifyBlank(fdisk_get_devfd(c), disk.bytes);
        require(!fdisk_create_disklabel(c, "gpt"), "GPT creation failed");
    } else {
        require(fdisk_is_label(c, GPT) && !fdisk_verify_disklabel(c)
                && !fdisk_label_is_changed(fdisk_get_label(c, nullptr)), "Requires intact GPT");
    }
    const auto entries = fdisk_get_npartitions(c);
    require(entries <= 128, "Unsupported GPT size");
    std::vector<Extent> existing;
    std::vector<unsigned> available;
    for (size_t i = 0; i < entries; ++i) {
        const auto used = fdisk_is_partition_used(c, i);
        require(used >= 0, "Cannot inspect GPT entry");
        if (!used) {
            available.push_back(static_cast<unsigned>(i + 1));
            continue;
        }
        fdisk_partition *raw = nullptr;
        require(!fdisk_get_partition(c, i, &raw) && raw, "Cannot inspect foreign extent");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(raw, fdisk_unref_partition);
        const auto start = fdisk_partition_get_start(raw);
        const auto length = fdisk_partition_get_size(raw);
        require(start < disk.bytes / disk.logical && length <= disk.bytes / disk.logical - start,
                "Invalid existing geometry");
        existing.push_back({start * disk.logical, length * disk.logical});
    }
    require(available.size() >= roles.size(), "Insufficient GPT slots");
    const auto layout = allocateRoles(disk, region, existing, input, overhead);
    require(layout.esp.start / disk.logical >= fdisk_get_first_lba(c)
            && (layout.recovery.start + layout.recovery.bytes) / disk.logical - 1 <= fdisk_get_last_lba(c),
            "Reserved GPT space");
    std::array<Partition, 4> partitions{};
    for (const auto role : roles) {
        const auto i = static_cast<size_t>(role);
        partitions[i] = {available[i], role == Role::Esp ? espType : linuxType,
                         expected ? expected->at(i).guid : line("/proc/sys/kernel/random/uuid"), layout[role], {}, {}, {}, {}};
        const auto &part = partitions[i];
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> item(fdisk_new_partition(),
                                                                                fdisk_unref_partition);
        std::unique_ptr<fdisk_parttype, decltype(&fdisk_unref_parttype)> type(
            fdisk_label_parse_parttype(fdisk_get_label(c, nullptr), part.type.c_str()), fdisk_unref_parttype);
        size_t index = 0;
        require(type && item && !fdisk_partition_set_partno(item.get(), part.number - 1)
                && !fdisk_partition_set_start(item.get(), part.range.start / disk.logical)
                && !fdisk_partition_set_size(item.get(), part.range.bytes / disk.logical)
                && !fdisk_partition_size_explicit(item.get(), 1)
                && !fdisk_partition_set_type(item.get(), type.get())
                && !fdisk_partition_set_uuid(item.get(), part.guid.c_str())
                && !fdisk_add_partition(c, item.get(), &index) && index == part.number - 1, "Cannot add role");
    }
    require(!fdisk_verify_disklabel(c), "Invalid planned GPT");
    for (const auto &part : partitions) {
        fdisk_partition *entry = nullptr;
        require(!fdisk_get_partition(c, part.number - 1, &entry) && entry, "Missing GPT role");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(entry, fdisk_unref_partition);
        const auto *type = fdisk_partition_get_type(entry);
        const auto *uuid = fdisk_partition_get_uuid(entry);
        require(type && fdisk_parttype_get_string(type) && uuid
                && !strcasecmp(fdisk_parttype_get_string(type), part.type.c_str())
                && !strcasecmp(uuid, part.guid.c_str())
                && fdisk_partition_get_start(entry) == part.range.start / disk.logical
                && fdisk_partition_get_size(entry) == part.range.bytes / disk.logical, "GPT differs from confirmation");
    }
    require(!expected || *expected == partitions, "Recomputed layout differs from consent");
    return partitions;
}
} // namespace tilanux::storage
