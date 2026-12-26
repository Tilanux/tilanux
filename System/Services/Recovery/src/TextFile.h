// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <cstddef>
#include <optional>
#include <string>

namespace tilanux::recovery {

// The contents of the regular file at `path`; none when nothing is there.
// Anything else at `path`, a file larger than `maximumBytes` or one that
// cannot be read is a failure.
Outcome<std::optional<std::string>> readTextFile(const std::string& path, std::size_t maximumBytes);

} // namespace tilanux::recovery
