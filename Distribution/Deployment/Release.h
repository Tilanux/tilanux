// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "Storage.h"

namespace tilanux::deployment {
struct Artifact {
    uint64_t size;
    std::string hash;
    void check(const Path &path) const;
};

struct Release {
    uint64_t sequence;
    std::string id;
    std::string commit;
    std::string recovery;
    std::string abi;
    Artifact system;
    Artifact rescue;
    Artifact manager;
    Artifact payload;
    Artifact runtime;
    Artifact identity;
    Artifact modules;
    std::string delta;
    std::string manifest;
    std::string signature;
    uint64_t installedBytes;
    uint64_t recoveryBytes;

    uint64_t offlineBytes() const;
    void checkOffline(const Path &directory) const;
};

Release verify(const Path &source, uint64_t minimum, const std::string &base);
} // namespace tilanux::deployment
