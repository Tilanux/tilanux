// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once
#include "Release.h"

namespace tilanux::installation {
void ensureBootFile(const MountedRole &boot, const Artifact &artifact, const Path &source, const Path &path);
void publishEntry(const MountedRole &boot, const Path &path, const std::string &contents);
void deploy(const Release &release, const ResolvedLayout &layout, const Path &root, const Path &package,
            const Progress &progress);
} // namespace tilanux::installation
