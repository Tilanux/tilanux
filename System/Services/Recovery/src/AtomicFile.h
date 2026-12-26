// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>
#include <string_view>
#include <sys/types.h>

namespace tilanux::recovery {

// Replaces the file at `path` with `contents` so a reader sees either the
// old or the new file, never a part: a temporary file in the same
// directory is written, given exactly `mode`, synced, renamed over the
// target, and the directory is synced. The mode is explicit, not derived
// from the umask or an existing file, because it is a security property
// here: the configuration is root-writable only and the status file is
// readable by every user. A missing parent directory is created with
// `directoryMode`; an existing one is left as it is.
Status replaceFile(const std::string& path, std::string_view contents, mode_t mode,
                   mode_t directoryMode = 0755);

} // namespace tilanux::recovery
