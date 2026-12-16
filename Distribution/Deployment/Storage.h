// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace tilanux::deployment {
namespace fs = std::filesystem;
using Path = fs::path;

void require(bool ok, const std::string &operation);
std::string read(const Path &path, size_t limit = 4096);
std::string line(const Path &path);
void publish(const Path &path, const std::string &contents, bool replace = true);
void flush(const Path &path);
std::string digest(const Path &path, uint64_t size = 0);
bool checksum(const std::string &value);
void run(const std::vector<std::string> &args);
std::string variable(const std::string &name);
struct Volumes {
    std::string disk;
    std::string esp;
    int partition = 0;
    std::string pool;
    std::string recovery;
};
Volumes discover(const std::string &uuid);
} // namespace tilanux::deployment
