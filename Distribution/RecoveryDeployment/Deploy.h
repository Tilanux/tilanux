// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once
#include "Release.h"

namespace tilanux::installation {
void deploy(const Release &release, const ResolvedLayout &layout, const Path &root, const Path &package,
            const Progress &progress);
} // namespace tilanux::installation
