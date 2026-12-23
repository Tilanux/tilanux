// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include "DBusTypes.h"

#include <fcntl.h>
#include <string>
#include <sys/file.h>

namespace tilanux::base {

enum class DirectoryLockMode { Shared, Exclusive };

// Non-blocking flock on a directory. The returned descriptor holds the lock
// until it is closed; an invalid descriptor means the directory could not be
// opened or the lock is held in a conflicting mode.
inline dbus::UnixFd lockDirectory(const std::string& path, DirectoryLockMode mode)
{
    const int raw = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (raw < 0)
        return {};
    auto fd = dbus::UnixFd::adopt(raw);
    const int operation = mode == DirectoryLockMode::Exclusive ? LOCK_EX : LOCK_SH;
    if (::flock(raw, operation | LOCK_NB) != 0)
        return {};
    return fd;
}

} // namespace tilanux::base
