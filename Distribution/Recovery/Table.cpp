// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"

#include <libfdisk/libfdisk.h>
#include <memory>
#include <strings.h>

namespace tilanux::recovery {
void stageTable(fdisk_context *c, const Plan &plan)
{
    const auto &disk = plan.disk;
    require(c && (plan.mode == Mode::Whole || plan.mode == Mode::Free)
            && (disk.sector == 512 || disk.sector == 4096)
            && fdisk_get_sector_size(c) == disk.sector && plan.roles.size() == 3, "Invalid GPT plan");
    if (plan.mode == Mode::Whole)
        require(!fdisk_create_disklabel(c, "gpt"), "GPT creation failed");
    else
        require(fdisk_is_label(c, GPT), "Missing shared GPT");
    for (const auto &part : plan.roles) {
        require(part.number && part.number <= 128 && part.range.bytes
                && part.range.start % disk.sector == 0 && part.range.bytes % disk.sector == 0
                && part.range.start < disk.bytes && part.range.bytes <= disk.bytes - part.range.start,
                "Invalid GPT extent");
        if (!part.format.empty())
            continue;
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> item(fdisk_new_partition(),
                                                                                fdisk_unref_partition);
        std::unique_ptr<fdisk_parttype, decltype(&fdisk_unref_parttype)> type(
            fdisk_label_parse_parttype(fdisk_get_label(c, nullptr), part.type.c_str()), fdisk_unref_parttype);
        size_t index = 0;
        require(type && item && !fdisk_partition_set_partno(item.get(), part.number - 1)
                && !fdisk_partition_set_start(item.get(), part.range.start / disk.sector)
                && !fdisk_partition_set_size(item.get(), part.range.bytes / disk.sector)
                && !fdisk_partition_size_explicit(item.get(), 1)
                && !fdisk_partition_set_type(item.get(), type.get())
                && !fdisk_partition_set_uuid(item.get(), part.guid.c_str())
                && !fdisk_add_partition(c, item.get(), &index) && index == part.number - 1, "Cannot add role");
    }
    require(!fdisk_verify_disklabel(c), "Invalid planned GPT");
    for (const auto &part : plan.roles) {
        fdisk_partition *entry = nullptr;
        require(!fdisk_get_partition(c, part.number - 1, &entry) && entry, "Missing GPT role");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(entry, fdisk_unref_partition);
        const auto *type = fdisk_partition_get_type(entry);
        const auto *uuid = fdisk_partition_get_uuid(entry);
        require(type && fdisk_parttype_get_string(type) && uuid
                && !strcasecmp(fdisk_parttype_get_string(type), part.type.c_str())
                && !strcasecmp(uuid, part.guid.c_str())
                && fdisk_partition_get_start(entry) == part.range.start / disk.sector
                && fdisk_partition_get_size(entry) == part.range.bytes / disk.sector, "GPT differs from confirmation");
    }
}
} // namespace tilanux::recovery
