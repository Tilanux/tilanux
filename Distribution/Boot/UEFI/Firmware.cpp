// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Boot.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
extern "C" {
#include <efivar/efiboot.h>
}

namespace tilanux::installation {
namespace {
std::string bootNumber(uint16_t number)
{
    char name[5]{};
    std::snprintf(name, sizeof(name), "%04X", static_cast<unsigned>(number));
    return name;
}

std::vector<uint16_t> order()
{
    const auto raw = readFile(variables / ("BootOrder" + globalVendor), 4096);
    require(raw.size() >= 6 && raw.size() % 2 == 0, "Invalid firmware boot order");
    std::vector<uint16_t> numbers((raw.size() - 4) / 2);
    std::memcpy(numbers.data(), raw.data() + 4, raw.size() - 4);
    return numbers;
}
} // namespace

void registerLoader(const ResolvedLayout &layout, bool fresh)
{
    constexpr auto loader = "\\EFI\\Tilanux\\shimx64.efi";
    const auto &part = layout[Role::Esp];
    const auto &disk = layout.disk().node;
    uint8_t path[1024]{};
    require(part.number <= 128, "Unsupported ESP partition number");
    const auto len = efi_generate_file_device_path_from_esp(path, sizeof(path), disk.c_str(),
        static_cast<int>(part.number), loader, EFIBOOT_ABBREV_HD);
    require(len > 0 && len <= static_cast<ssize_t>(sizeof(path)), "Cannot construct firmware device path");
    uint8_t option[2048]{};
    unsigned char title[] = "Tilanux";
    const auto size = efi_loadopt_create(option, sizeof(option), 1, reinterpret_cast<efidp>(path), len, title, nullptr, 0);
    require(size > 0 && size <= static_cast<ssize_t>(sizeof(option)), "Cannot encode firmware option");
    const auto matches = [&](uint16_t number) {
        const auto file = variables / ("Boot" + bootNumber(number) + globalVendor);
        if (!fs::exists(file))
            return false;
        const auto data = readFile(file, 65536);
        return data.size() == static_cast<size_t>(size) + 4 && !std::memcmp(data.data() + 4, option, data.size() - 4);
    };

    const auto before = order();
    if (std::none_of(before.begin(), before.end(), matches)) {
        require(fresh, "Tilanux firmware option missing. Use firmware selection on the dedicated ESP.");
        run({"/usr/bin/efibootmgr", "--create", "--disk", disk, "--part", std::to_string(part.number),
             "--label", "Tilanux", "--loader", loader});
        const auto after = order();
        require(after.size() == before.size() + 1 && matches(after.front())
                && std::equal(before.begin(), before.end(), after.begin() + 1),
                "Tilanux firmware registration failed. Use the dedicated ESP fallback.");
    } else if (!matches(before.front())) {
        require(!fs::exists(variables / ("BootNext" + globalVendor)), "Another firmware restart is pending");
        const auto number = *std::find_if(before.begin(), before.end(), matches);
        run({"/usr/bin/efibootmgr", "--bootnext", bootNumber(number)});
        const auto next = readFile(variables / ("BootNext" + globalVendor), 6);
        require(order() == before && next.size() == 6 && !std::memcmp(next.data() + 4, &number, 2),
                "Firmware rejected one-shot installed boot");
    }
}
} // namespace tilanux::installation
