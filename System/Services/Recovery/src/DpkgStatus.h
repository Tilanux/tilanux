// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>

namespace tilanux::recovery {

// dpkg's database of the installed packages and their states. Its digest
// identifies the package state of the system: an automatic snapshot records
// the digest it was taken at, and the hook takes no second snapshot of the
// same state. APT holds dpkg's frontend lock through the transaction, so
// no other package manager frontend changes it while the hook reads it.
inline constexpr char kDpkgStatusPath[] = "/var/lib/dpkg/status";

// The SHA-256 of the file at `path` as 64 lowercase hexadecimal digits, the
// form the automatic snapshot marker carries. A file that cannot be read to
// its end is a failure.
Outcome<std::string> dpkgStatusDigest(const std::string& path = kDpkgStatusPath);

} // namespace tilanux::recovery
