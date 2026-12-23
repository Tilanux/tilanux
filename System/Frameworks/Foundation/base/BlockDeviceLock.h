// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include "DBusTypes.h"

#include <fcntl.h>
#include <string>
#include <sys/file.h>

namespace tilanux::base {

// Lock the kernel's whole-disk directory. Both privileged and unprivileged
// clients can open it without granting access to the device or blocking udev.
enum class DiskAccess { Utility, Installation };

inline dbus::UnixFd lockDisk(const std::string& device, DiskAccess access, const std::string& sys = "/sys")
{
    if (!device.starts_with("/dev/") || device.find('/', 5) != std::string::npos)
        return {};
    const auto path = sys + "/block/" + device.substr(5);
    const int raw = ::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (raw < 0)
        return {};
    auto fd = dbus::UnixFd::adopt(raw);
    const int mode = access == DiskAccess::Installation ? LOCK_EX : LOCK_SH;
    if (::flock(raw, mode | LOCK_NB) != 0)
        return {};
    return fd;
}

// Exclude live session termination across dispatch, authorization and writes.
inline dbus::UnixFd reserveLiveSession(bool ending)
{
    const int raw = ::open("/run/live", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (raw < 0)
        return {};
    auto fd = dbus::UnixFd::adopt(raw);
    if (::flock(raw, (ending ? LOCK_EX : LOCK_SH) | LOCK_NB) != 0)
        return {};
    return fd;
}

} // namespace tilanux::base
