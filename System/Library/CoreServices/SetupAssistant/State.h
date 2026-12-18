// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "Setup.h"
#include "core/ScopedFd.h"
#include <filesystem>
#include <nlohmann/json.hpp>

namespace tilanux::setup {
using Json = nlohmann::json;
using Path = std::filesystem::path;

inline void require(bool ok, Result failure)
{
    if (!ok)
        throw failure;
}

std::string readFile(const Path &path);
void publish(const Path &path, const std::string &bytes, mode_t mode);
Json state();
void save(const Json &record);
ScopedFd data(const Json &record);
bool configured();
Reply process(const Request &request);
} // namespace tilanux::setup
