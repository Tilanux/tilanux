// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include "DirectoryLock.h"

#include <string>

namespace tilanux::base {

// Lock the kernel's whole-disk directory. Both privileged and unprivileged
// clients can open it without granting access to the device or blocking udev.
enum class DiskAccess { Utility, Installation };

inline dbus::UnixFd lockDisk(const std::string& device, DiskAccess access, const std::string& sys = "/sys")
{
    if (!device.starts_with("/dev/") || device.find('/', 5) != std::string::npos)
        return {};
    return lockDirectory(sys + "/block/" + device.substr(5),
                         access == DiskAccess::Installation ? DirectoryLockMode::Exclusive : DirectoryLockMode::Shared);
}

} // namespace tilanux::base
