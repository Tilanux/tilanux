// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Layout.h"

#include "base/File.h"
#include "base/JSON.h"
#include "base/Hash.h"
#include "base/Process.h"
#include "base/Strings.h"

#include <chrono>
#include <unistd.h>

namespace json = tilanux::base::json;
namespace strings = tilanux::base::strings;

// The partition number at the end of a device node: 2 for /dev/sda2 and
// /dev/nvme0n1p2.
static int numberOf(const std::string& node)
{
    size_t digits = node.size();
    while (digits > 0 && node[digits - 1] >= '0' && node[digits - 1] <= '9')
        --digits;
    return strings::toNumber<int>(std::string_view(node).substr(digits)).value_or(0);
}

static std::optional<std::string> output(const std::string& program, const std::vector<std::string>& arguments)
{
    bool ok = false;
    tilanux::base::Process process;
    process.onFinished = [&ok](int code, bool crashed) { ok = !crashed && code == 0; };
    if (!process.start(program, arguments) || !process.waitForFinished(std::chrono::seconds(10)) || !ok)
        return std::nullopt;
    return process.standardOutput();
}

std::optional<installer::DiskLayout> parseSfdisk(std::string_view text)
{
    const std::optional<json::Value> document = json::Value::parse(text);
    if (!document || !(*document)["partitiontable"].isObject())
        return std::nullopt;
    const json::Value& table = (*document)["partitiontable"];
    installer::DiskLayout layout;
    layout.disk = table["device"].toString();
    layout.table = table["label"].toString();
    layout.sectorSize = uint64_t(table["sectorsize"].toInt(512));
    if (layout.sectorSize < 512 || layout.sectorSize > 65536 || (layout.sectorSize & (layout.sectorSize - 1)))
        return std::nullopt;
    for (const json::Value& entry : table["partitions"].toArray()) {
        installer::ExistingPartition partition;
        partition.path = entry["node"].toString();
        partition.number = numberOf(partition.path);
        if (partition.number <= 0 || entry["start"].toInt() <= 0 || entry["size"].toInt() <= 0
            || uint64_t(entry["start"].toInt()) > UINT64_MAX / layout.sectorSize
            || uint64_t(entry["size"].toInt()) > UINT64_MAX / layout.sectorSize)
            return std::nullopt;
        partition.start = uint64_t(entry["start"].toInt()) * layout.sectorSize;
        partition.size = uint64_t(entry["size"].toInt()) * layout.sectorSize;
        partition.type = strings::toAsciiLower(entry["type"].toString());
        layout.partitions.push_back(std::move(partition));
    }
    return layout;
}

// lsblk nests partitions under their disk, or lists them beside it.
static void addDeviceFileSystems(installer::DiskLayout& layout, const json::Value& devices)
{
    for (const json::Value& device : devices.toArray()) {
        for (installer::ExistingPartition& partition : layout.partitions) {
            if (partition.path != device["path"].toString())
                continue;
            partition.fsType = device["fstype"].toString();
            partition.label = device["label"].toString();
        }
        addDeviceFileSystems(layout, device["children"]);
    }
}

void addFileSystems(installer::DiskLayout& layout, std::string_view lsblkJson)
{
    if (const std::optional<json::Value> document = json::Value::parse(lsblkJson))
        addDeviceFileSystems(layout, (*document)["blockdevices"]);
}

uint64_t diskSequence(const std::string& disk, const std::string& sys)
{
    const auto name = disk.substr(disk.rfind('/') + 1);
    const auto value = tilanux::base::file::read(sys + "/block/" + name + "/diskseq");
    return value ? strings::toNumber<uint64_t>(strings::simplified(*value)).value_or(0) : 0;
}

std::optional<installer::DiskLayout> readLayout(const std::string& disk, const std::string& sys)
{
    const auto sequence = diskSequence(disk, sys);
    if (!sequence)
        return std::nullopt;
    const auto inventory = output("lsblk", {"--json", "--bytes", "--list", "--output",
                                           "PATH,SIZE,LOG-SEC,PTTYPE,PTUUID,PARTUUID,FSTYPE,UUID,LABEL", disk});
    if (!inventory)
        return std::nullopt;
    auto table = output("sfdisk", {"--json", disk});
    if (!table && !output("sfdisk", {"--list", disk}))
        return std::nullopt;
    if (sequence != diskSequence(disk, sys))
        return std::nullopt;
    return diskSnapshot(disk, sequence, *inventory, table.value_or(""));
}

std::optional<installer::DiskLayout> diskSnapshot(const std::string& disk, uint64_t sequence,
                                                   const std::string& inventory, const std::string& table)
{
    const auto document = json::Value::parse(inventory);
    if (!sequence || !document)
        return std::nullopt;
    const auto& devices = (*document)["blockdevices"].toArray();
    if (devices.empty() || devices.front()["path"].toString() != disk || devices.front()["size"].toInt() <= 0)
        return std::nullopt;
    const auto& device = devices.front();
    installer::DiskLayout layout;
    if (!table.empty()) {
        auto parsed = parseSfdisk(table);
        if (!parsed || parsed->disk != disk || parsed->table.empty())
            return std::nullopt;
        layout = std::move(*parsed);
    } else if (!device["pttype"].toString().empty() || devices.size() != 1) {
        return std::nullopt;
    }
    layout.disk = disk;
    layout.size = uint64_t(device["size"].toInt());
    if (table.empty())
        layout.sectorSize = uint64_t(device["log-sec"].toInt());
    if (layout.sectorSize < 512 || installer::kMiB % layout.sectorSize
        || layout.sectorSize != uint64_t(device["log-sec"].toInt()))
        return std::nullopt;
    for (const auto& part : layout.partitions) {
        if (part.start >= layout.size || part.size > layout.size - part.start)
            return std::nullopt;
    }
    addDeviceFileSystems(layout, (*document)["blockdevices"]);
    using Hash = tilanux::base::CryptographicHash;
    layout.sequence = sequence;
    layout.snapshot = Hash::hashHex(std::to_string(sequence) + ":" + table + ":" + inventory, Hash::Algorithm::Sha256);
    return layout;
}

std::vector<std::string> availableFileSystems()
{
    std::vector<std::string> types;
    for (const std::string& type : installer::fileSystems()) {
        const std::string program = mkfsCommand(type, {}).front();
        if (::access(("/usr/sbin/" + program).c_str(), X_OK) == 0 || ::access(("/sbin/" + program).c_str(), X_OK) == 0)
            types.push_back(type);
    }
    return types;
}

std::vector<std::string> mkfsCommand(const std::string& fsType, const std::string& label)
{
    std::vector<std::string> command;
    if (fsType == "ext4")
        command = {"mkfs.ext4", "-F", "-q"};
    else if (fsType == "btrfs")
        command = {"mkfs.btrfs", "-f", "-q"};
    else if (fsType == "xfs")
        command = {"mkfs.xfs", "-f", "-q"};
    else if (fsType == "vfat")
        command = {"mkfs.vfat", "-F", "32"};
    else
        command = {"mkswap"};
    if (!label.empty()) {
        command.push_back(fsType == "vfat" ? "-n" : "-L");
        command.push_back(label);
    }
    return command;
}
