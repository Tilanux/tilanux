// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.
#pragma once

#include "Release.h"

namespace tilanux::installation {
inline const Path managementPath = "var/lib/tilanux-recovery";
inline const Path selectionPath = "var/lib/tilanux/recovery.json";

struct Image {
    explicit Image(const Json &manifest);
    Json metadata;
    std::string id, abi, package, version;
    Artifact runtime, kernel, initramfs;
    uint64_t unpackBytes() const;
    Path entry(const Path &esp) const;
    void checkRuntime(const Path &volume) const;
    void checkBoot(const Path &volume, const Path &esp, const Partition &part) const;
    void checkPackage(const Path &root, bool configured) const;
    void recordReady(const Path &volume, const Partition &part) const;
    void requireReady(const Path &volume, const Partition &part) const;
};

void publishEntry(const MountedRole &boot, const Path &path, const std::string &contents);
void checkRetention(const Path &volume, const Path &esp, const Partition &part, const std::string &id);
void prepareImage(const Image &image, const ResolvedLayout &layout, const Path &root);
void activateImage(const Image &image, const ResolvedLayout &layout, const Path &root);
void deploy(const Release &release, const ResolvedLayout &layout, const Path &root, const Path &package,
            const Progress &progress);
void packageAction(const std::string &action, const Image &image, const ResolvedLayout &layout,
                   const std::string &association);
} // namespace tilanux::installation
