// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"

#include <cstdio>
#include <libfdisk/libfdisk.h>
#include <memory>
#include <unistd.h>

using namespace tilanux::recovery;

namespace {
constexpr uint64_t MiB = 1ULL << 20;

void verifyGeometry(uint32_t sector)
{
    const auto closeFile = [](FILE *file) { fclose(file); };
    std::unique_ptr<FILE, decltype(closeFile)> image(tmpfile(), closeFile);
    require(image && !ftruncate(fileno(image.get()), 1024 * MiB), "Disposable GPT fixture");
    const auto load = [&] {
        std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)> c(fdisk_new_context(), fdisk_unref_context);
        require(c && !fdisk_disable_dialogs(c.get(), 1) && !fdisk_save_user_sector_size(c.get(), 4096, sector)
                && !fdisk_assign_device_by_fd(c.get(), fileno(image.get()), "fixture", 0), "Test geometry");
        return c;
    };
    Plan plan{};
    plan.mode = Mode::Whole;
    plan.disk.bytes = 1024 * MiB;
    plan.disk.sector = sector;
    plan.roles = {
        {1, "c12a7328-f81f-11d2-ba4b-00a0c93ec93b", "77d207de-9bae-4bec-a3fd-d900c01e254a",
         {MiB, 128 * MiB}, {}, {}, {}},
        {2, "9274d304-d613-471b-a95d-2f3f2573cc85", "372516ce-ae37-465b-968e-79be6944c2d2",
         {129 * MiB, 640 * MiB}, {}, {}, {}},
        {3, "e7d586d4-e82c-4e29-a8d7-a5262d3f19b0", "05cd4df4-fc66-4689-967f-43e48c2ce9b0",
         {769 * MiB, 254 * MiB}, {}, {}, {}}};
    auto c = load();
    stageTable(c.get(), plan);
    require(!fdisk_write_disklabel(c.get()), "Write disposable GPT");
    c.reset();
    c = load();
    require(fdisk_is_label(c.get(), GPT) && !fdisk_verify_disklabel(c.get()), "Read back GPT");
    plan.mode = Mode::Free;
    plan.roles[0].format = "vfat";
    require(!fdisk_delete_partition(c.get(), 1) && !fdisk_delete_partition(c.get(), 2), "Free fixture space");
    stageTable(c.get(), plan);
    // The confirmed ESP must match the one that was read from disk.
    plan.roles[0].range.start += MiB;
    require(!fdisk_delete_partition(c.get(), 1) && !fdisk_delete_partition(c.get(), 2), "Free fixture space");
    try {
        stageTable(c.get(), plan);
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::logic_error("Accepted displaced shared ESP");
}
} // namespace

int main()
{
    verifyGeometry(512);
    verifyGeometry(4096);
}
