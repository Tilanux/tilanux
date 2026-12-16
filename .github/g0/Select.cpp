// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <blkid/blkid.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <strings.h>

namespace {
namespace fs = std::filesystem;

std::string loaderVariable(const std::string& name)
{
    const auto path = "/sys/firmware/efi/efivars/" + name + "-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f";
    std::ifstream file(path, std::ios::binary);
    file.ignore(4);
    std::string result;
    for (int i = 0; i < 256; ++i) {
        const int byte = file.get();
        if (file.get() != 0 || byte < 0 || byte > 127)
            break;
        if (byte == 0)
            return result;
        result += static_cast<char>(byte);
    }
    throw std::runtime_error("invalid loader variable " + name);
}

std::string bootDisk()
{
    const auto esp = loaderVariable("LoaderDevicePartUUID");
    const auto loader = loaderVariable("LoaderInfo");
    if (esp.size() != 36 || !loader.starts_with("systemd-boot "))
        throw std::runtime_error("wrong boot path");
    std::ifstream role("/role");
    std::string id;
    role >> id;
    const auto selected = loaderVariable("LoaderEntrySelected");
    if (!((id == "R" && (selected == "recovery.conf" || selected == "tilanux-r.conf")) ||
          (id == "A" && selected == "tilanux-a.conf") ||
          (id == "B" && selected == "tilanux-b.conf")))
        throw std::runtime_error("entry and UKI disagree");
    std::cerr << "G0 selected " << selected << '\n';
    std::cerr << "G0 loader " << loader << " ESP " << esp << '\n';
    std::string match;
    for (const auto& entry : fs::directory_iterator("/sys/block")) {
        const auto name = entry.path().filename().string();
        if (name.size() != 3 || !name.starts_with("vd"))
            continue;
        const std::string device = "/dev/" + name;
        std::unique_ptr<blkid_struct_probe, decltype(&blkid_free_probe)> probe(
            blkid_new_probe_from_filename(device.c_str()), blkid_free_probe);
        if (!probe)
            throw std::runtime_error("unreadable disk");
        const auto partitions = blkid_probe_get_partitions(probe.get());
        if (!partitions)
            throw std::runtime_error("unreadable GPT");
        const auto first = blkid_partlist_get_partition_by_partno(partitions, 1);
        if (!first || !blkid_partition_get_uuid(first) || strcasecmp(esp.c_str(), blkid_partition_get_uuid(first)) != 0)
            continue;
        if (!match.empty())
            throw std::runtime_error("ambiguous ESP");
        match = device;
    }
    if (match.empty())
        throw std::runtime_error("unknown ESP");
    return match;
}
} // namespace

int main()
{
    try {
        const auto device = bootDisk();
        std::cout << device << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "G0 refusal " << error.what() << '\n';
        return 1;
    }
}
