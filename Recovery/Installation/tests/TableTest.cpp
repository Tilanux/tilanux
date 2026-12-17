// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Storage.h"

#include <cstdio>
#include <libfdisk/libfdisk.h>
#include <memory>
#include <strings.h>
#include <unistd.h>

using namespace tilanux::storage;

namespace {

void verifyGeometry(uint32_t sector)
{
    const auto closeFile = [](FILE *file) { fclose(file); };
    std::unique_ptr<FILE, decltype(closeFile)> image(tmpfile(), closeFile);
    require(image && !ftruncate(fileno(image.get()), 80 * GiB), "Disposable GPT fixture");
    const auto load = [&] {
        std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)> c(fdisk_new_context(), fdisk_unref_context);
        require(c && !fdisk_disable_dialogs(c.get(), 1) && !fdisk_save_user_sector_size(c.get(), 4096, sector)
                && !fdisk_assign_device_by_fd(c.get(), fileno(image.get()), "fixture", 0), "Test geometry");
        return c;
    };
    const Footprint input{MiB, MiB, MiB, MiB, GiB, 0, GiB, GiB, GiB};
    const Geometry disk{80 * GiB, sector, 4096};
    const Extent region{MiB, disk.bytes - 2 * MiB};
    auto c = load();
    const auto blocked = [&](Extent extent) {
        try {
            stageTable(c.get(), disk, extent, input, {});
        } catch (const std::runtime_error &) {
            return;
        }
        throw std::logic_error("Unsafe table accepted");
    };
    require(pwrite(fileno(image.get()), "x", 1, 16 * MiB) == 1, "Set unknown disk data");
    blocked(region);
    require(!fdisk_has_label(c.get()), "Unknown disk was initialized");
    require(!ftruncate(fileno(image.get()), 0) && !ftruncate(fileno(image.get()), 80 * GiB), "Clear fixture");
    const auto initial = stageTable(c.get(), disk, region, input, {});
    c.reset();
    c = load();
    auto different = initial;
    different[1].range.bytes += MiB;
    bool rejected = false;
    try {
        stageTable(c.get(), disk, region, input, {}, &different);
    } catch (const std::runtime_error &) {
        rejected = true;
    }
    require(rejected, "Changed confirmation accepted");
    c.reset();
    c = load();
    require(stageTable(c.get(), disk, region, input, {}, &initial) == initial,
            "Cannot commit exact confirmed partition identities");
    require(!fdisk_write_disklabel(c.get()), "Write disposable GPT");
    c.reset();
    c = load();
    require(fdisk_is_label(c.get(), GPT) && !fdisk_verify_disklabel(c.get()), "Read back GPT");
    blocked(region);
    for (size_t i = 1; i < 4; ++i)
        require(!fdisk_delete_partition(c.get(), i), "Free fixture space");
    require(!fdisk_write_disklabel(c.get()), "Commit fixture foreign ESP");
    c.reset();
    c = load();
    const auto start = initial[1].range.start;
    const auto dual = stageTable(c.get(), disk, {start, disk.bytes - MiB - start}, input, {});
    require(dual[0].number == 2 && dual[0].type == espType && dual[0].guid != initial[0].guid
            && !fdisk_write_disklabel(c.get()), "Independent ESP");
    c.reset();
    c = load();
    require(!fdisk_verify_disklabel(c.get()), "Invalid dual GPT");
    for (size_t i = 0; i < 5; ++i) {
        fdisk_partition *raw = nullptr;
        require(!fdisk_get_partition(c.get(), i, &raw) && raw, "Read partition");
        std::unique_ptr<fdisk_partition, decltype(&fdisk_unref_partition)> owner(raw, fdisk_unref_partition);
        const auto &part = i ? dual[i - 1] : initial[0];
        require(!strcasecmp(fdisk_partition_get_uuid(raw), part.guid.c_str())
                && fdisk_partition_get_size(raw) == part.range.bytes / sector
                && fdisk_partition_get_start(raw) == part.range.start / sector, "GPT changed");
    }
    for (size_t i = 1; i < 5; ++i)
        require(!fdisk_delete_partition(c.get(), i), "Restore free extent");
    require(!fdisk_write_disklabel(c.get()), "Persist original supported GPT");
    // A recoverable backup GPT does not authorize automatic repair of the primary.
    c.reset();
    require(pwrite(fileno(image.get()), "X", 1, sector) == 1, "Damage primary GPT signature");
    c = load();
    blocked({start, disk.bytes - MiB - start});
    c.reset();
    require(pwrite(fileno(image.get()), "X", 1, static_cast<off_t>(disk.bytes - sector)) == 1,
            "Damage backup GPT signature");
    c = load();
    blocked(region);
}
} // namespace

int main()
{
    verifyGeometry(512);
    verifyGeometry(4096);
}
