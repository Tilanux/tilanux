// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::system {

struct ProcessorInfo {
    std::string model;
    unsigned logicalProcessors = 0;
};

struct StorageInfo {
    uint64_t totalBytes;
    uint64_t usedBytes;
};

struct GraphicsDevice {
    std::string id;
    std::string device;
    std::string name;
    std::string driver;
    std::string pciSlot;
    bool primary = false;
};

struct SystemInfo {
    bool laptop = false;
    std::vector<GraphicsDevice> graphics;
    std::string model;
    std::string release;
    std::string base;
    std::string architecture;
    std::string kernel;
    ProcessorInfo cpu;
    std::optional<uint64_t> usableMemoryBytes;
    std::optional<StorageInfo> root;
};

SystemInfo systemInfo();
std::vector<GraphicsDevice> graphicsDevices(const std::string& sysRoot = "/sys");
ProcessorInfo processorInfo(const std::string& procRoot = "/proc");
std::string computerModel();
std::string computerModel(const std::string& vendor, const std::string& family, const std::string& product,
                          const std::string& deviceTreeModel);
std::string baseSystem();
std::string prettyProductName();

} // namespace tilanux::system
