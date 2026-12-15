// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "tilanux/system/system_info.h"

namespace settings::about {
std::string formatByteSize(double size);
std::string processor(const tilanux::system::ProcessorInfo& cpu);
std::string storage(const std::optional<tilanux::system::StorageInfo>& root);
} // namespace settings::about
