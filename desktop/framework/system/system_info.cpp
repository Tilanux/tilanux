// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "system_info.h"

#include "fileutil.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>

#include "base/strings.h"

namespace tilanux::system {

static std::string unquoted(std::string value)
{
    if (value.size() >= 2 && (value.front() == '"' || value.front() == '\'') && value.back() == value.front())
        value = value.substr(1, value.size() - 2);
    std::string result;
    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size())
            ++i;
        result += value[i];
    }
    return result;
}

static std::string osReleaseField(const std::string& path, const std::string& key)
{
    std::ifstream file(path);
    if (!file)
        return {};
    std::string line;
    while (std::getline(file, line)) {
        if (line.starts_with(key + "="))
            return unquoted(line.substr(key.size() + 1));
    }
    return {};
}

static std::string osRelease(const std::string& key)
{
    for (const char* path : {"/etc/os-release", "/usr/lib/os-release"}) {
        std::ifstream file(path);
        if (!file)
            continue;
        std::string line;
        while (std::getline(file, line)) {
            if (line.starts_with(key + "="))
                return unquoted(line.substr(key.size() + 1));
        }
        // The first readable file is the one that counts.
        return {};
    }
    return {};
}

std::string prettyProductName()
{
    std::string name = osRelease("PRETTY_NAME");
    if (!name.empty())
        return name;
    utsname system;
    if (uname(&system) == 0)
        return std::string(system.sysname) + " " + system.release;
    return {};
}

// Tilanux's own os-release fields: the file tilanux-release installs is
// the authority — on a system installed from an older image, /etc/os-release
// can still be the base snapshot live-build's bootstrap left there, which
// says nothing about Tilanux.
static std::string tilanuxOsRelease(const std::string& key)
{
    for (const char* path : {"/usr/lib/os-release", "/etc/os-release"}) {
        const std::string value = osReleaseField(path, key);
        if (!value.empty())
            return value;
    }
    return {};
}

std::string tilanuxRelease()
{
    std::string version = tilanuxOsRelease("VERSION");
    if (!version.empty())
        return version;
    return tilanuxOsRelease("PRETTY_NAME");
}

std::string baseSystem()
{
    // The Debian os-release that tilanux-release's dpkg diversion keeps
    // beside Tilanux's own. Only this file says what the base is; without
    // it there is nothing honest to show.
    return osReleaseField("/usr/lib/os-release.debian", "PRETTY_NAME");
}

static std::string firmwareString(const char* path)
{
    std::ifstream file(path);
    if (!file)
        return {};
    std::stringstream stream;
    stream << file.rdbuf();
    std::string value = stream.str();
    // Device tree strings end in a NUL byte, DMI ones in a newline.
    const size_t end = value.find_last_not_of(std::string(" \t\n\0", 4));
    value.erase(end == std::string::npos ? 0 : end + 1);
    const size_t begin = value.find_first_not_of(" \t");
    return begin == std::string::npos ? std::string() : value.substr(begin);
}

// Firmware vendors leave these in fields they never filled in.
static bool isPlaceholder(const std::string& value)
{
    static const char* const placeholders[] = {
        "",
        "to be filled by o.e.m.",
        "system product name",
        "system manufacturer",
        "default string",
        "not applicable",
        "not specified",
        "o.e.m.",
        "none",
    };
    const std::string lowered = tilanux::base::strings::toAsciiLower(value);
    for (const char* placeholder : placeholders) {
        if (lowered == placeholder)
            return true;
    }
    return false;
}

std::string computerModel(const std::string& vendor, const std::string& family, const std::string& product,
                          const std::string& deviceTreeModel)
{
    const auto manufacturer = base::strings::toAsciiLower(vendor);
    const auto machine = base::strings::toAsciiLower(product);
    // Virtual chipsets identify the emulation target, not the host computer.
    if (manufacturer == "qemu" || machine.starts_with("standard pc (")
        || machine == "virtualbox" || machine == "virtual machine"
        || machine.starts_with("vmware virtual platform") || machine == "kvm")
        return {};
    std::string model = !isPlaceholder(family) ? family : !isPlaceholder(product) ? product : std::string();
    if (model.empty())
        return isPlaceholder(deviceTreeModel) ? std::string() : deviceTreeModel;
    if (isPlaceholder(vendor))
        return model;

    const std::string vendorWord = tilanux::base::strings::toAsciiLower(vendor.substr(0, vendor.find(' ')));
    const std::string loweredModel = tilanux::base::strings::toAsciiLower(model);
    if (loweredModel.starts_with(vendorWord)
        && (loweredModel.size() == vendorWord.size() || loweredModel[vendorWord.size()] == ' '))
        return model;
    return vendor + " " + model;
}

std::string computerModel()
{
    return computerModel(firmwareString("/sys/class/dmi/id/sys_vendor"),
                         firmwareString("/sys/class/dmi/id/product_family"),
                         firmwareString("/sys/class/dmi/id/product_name"),
                         firmwareString("/sys/firmware/devicetree/base/model"));
}

std::string architecture()
{
    utsname system;
    if (uname(&system) != 0)
        return {};
    const std::string machine = system.machine;
    if (machine == "aarch64")
        return "arm64";
    if (machine == "i486" || machine == "i586" || machine == "i686")
        return "i386";
    return machine;
}

std::string kernelVersion()
{
    utsname system;
    return uname(&system) == 0 ? system.release : std::string();
}

ProcessorInfo processorInfo(const std::string& procRoot)
{
    std::ifstream file(procRoot + "/cpuinfo");
    ProcessorInfo info;
    std::string line;
    while (std::getline(file, line)) {
        const auto colon = line.find(':');
        if (colon == std::string::npos)
            continue;
        const auto key = base::strings::trimmed(std::string_view(line).substr(0, colon));
        if (key == "processor")
            ++info.logicalProcessors;
        if (info.model.empty() && (key == "model name" || key == "Hardware"))
            info.model = base::strings::trimmed(std::string_view(line).substr(colon + 1));
    }
    return info;
}

namespace {

using namespace tilanux::resources;

static bool isCard(std::string_view name)
{
    return name.size() > 4 && name.starts_with("card")
           && std::all_of(name.begin() + 4, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}

static std::string lower(std::string_view text)
{
    std::string result(text);
    for (char& c : result) {
        if (c >= 'A' && c <= 'Z')
            c = char(c - 'A' + 'a');
    }
    return result;
}

static std::string pciName(std::string_view vendor, std::string_view device)
{
    const std::string vendorId = lower(vendor.starts_with("0x") ? vendor.substr(2) : vendor);
    const std::string deviceId = lower(device.starts_with("0x") ? device.substr(2) : device);
    if (vendorId.size() != 4 || deviceId.size() != 4)
        return {};

    for (const char* path : {"/usr/share/misc/pci.ids", "/usr/share/hwdata/pci.ids"}) {
        const std::string ids = readFile(path);
        if (ids.empty())
            continue;
        bool inVendor = false;
        for (const std::string_view line : split(ids, '\n')) {
            if (line.empty() || line.starts_with('#'))
                continue;
            if (line[0] != '\t') {
                if (inVendor)
                    return {};
                inVendor = line.starts_with(vendorId + "  ");
            } else if (inVendor && line.starts_with("\t" + deviceId + "  ")) {
                return validUtf8(trimmed(line.substr(7)));
            }
        }
        return {};
    }
    return {};
}

} // namespace

std::vector<GraphicsDevice> graphicsDevices(const std::string& sysRoot)
{
    using namespace tilanux::resources;
    std::vector<GraphicsDevice> cards;
    const std::string drm = sysRoot + "/class/drm";
    for (const auto& entry : directoryEntries(drm)) {
        if (!isCard(entry))
            continue;
        GraphicsDevice card;
        card.id = entry;
        card.device = drm + '/' + entry + "/device";
        if (!fileExists(card.device))
            continue;
        std::string driver;
        const auto uevent = readFile(card.device + "/uevent");
        for (const std::string_view line : split(uevent, '\n')) {
            if (line.starts_with("PCI_SLOT_NAME="))
                card.pciSlot = std::string(line.substr(14));
            else if (line.starts_with("DRIVER="))
                driver = validUtf8(line.substr(7));
        }
        card.primary = trimmed(readFile(card.device + "/boot_vga")) == "1";
        card.driver = validUtf8(fileName(symLinkTarget(card.device + "/driver")));
        if (card.driver.empty())
            card.driver = driver;
        card.name = validUtf8(trimmed(readFile(card.device + "/product_name")));
        if (card.name.empty())
            card.name = pciName(trimmed(readFile(card.device + "/vendor")), trimmed(readFile(card.device + "/device")));
        if (card.name.empty())
            card.name = card.driver.empty() ? entry : card.driver;
        cards.push_back(std::move(card));
    }
    std::sort(cards.begin(), cards.end(), [](const auto& a, const auto& b) {
        return a.primary != b.primary ? a.primary : a.id < b.id;
    });
    return cards;
}

SystemInfo systemInfo()
{
    SystemInfo info;
    info.model = computerModel();
    const auto chassis = firmwareString("/sys/class/dmi/id/chassis_type");
    info.laptop = chassis == "8" || chassis == "9" || chassis == "10" || chassis == "14";
    info.graphics = graphicsDevices();
    info.release = tilanuxRelease();
    info.base = baseSystem();
    info.architecture = architecture();
    info.kernel = kernelVersion();
    info.cpu = processorInfo();
    struct sysinfo memory;
    if (sysinfo(&memory) == 0 && memory.mem_unit)
        info.usableMemoryBytes = uint64_t(memory.totalram) * memory.mem_unit;
    struct statvfs root;
    if (statvfs("/", &root) == 0 && root.f_frsize && root.f_blocks >= root.f_bfree)
        info.root = StorageInfo{uint64_t(root.f_blocks) * root.f_frsize,
                                uint64_t(root.f_blocks - root.f_bfree) * root.f_frsize};
    return info;
}

} // namespace tilanux::system
