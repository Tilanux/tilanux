// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include "DirectoryLock.h"

#include <filesystem>
#include <system_error>

namespace tilanux::base {

// Keep an installation session from ending while an installation runs: the
// installation service holds the reservation shared across dispatch,
// authorization and writes, and the installation session manager takes it
// exclusively when ending, so ending waits for any in-flight installation.
// The lock lives on the installer's own runtime directory, created on first
// use; no behaviour is inferred from the filesystem.
inline dbus::UnixFd reserveInstallationSession(bool ending)
{
    std::error_code error;
    std::filesystem::create_directories("/run/tilanux-installer/session", error);
    return lockDirectory("/run/tilanux-installer/session",
                         ending ? DirectoryLockMode::Exclusive : DirectoryLockMode::Shared);
}

} // namespace tilanux::base
