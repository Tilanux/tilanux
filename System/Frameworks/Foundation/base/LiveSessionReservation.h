// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once
#include "DirectoryLock.h"
namespace tilanux::base {
// Exclude live session termination across dispatch, authorization and writes.
// Installation work holds /run/live shared; ending the session takes it exclusive.
inline dbus::UnixFd reserveLiveSession(bool ending)
{
    return lockDirectory("/run/live", ending ? DirectoryLockMode::Exclusive : DirectoryLockMode::Shared);
}
} // namespace tilanux::base
