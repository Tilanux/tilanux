// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>

namespace tilanux::recovery {

// Serializes every operation on the recovery state and the snapshots:
// enabling, disabling, listing for status, and (with the transaction hook)
// creating, pruning and restoring snapshots. Root-owned, mode 0600.
inline constexpr char kRecoveryLockPath[] = "/run/tilanux-recovery.lock";

// An exclusive flock(2) on the lock file, held for the object's lifetime.
// The kernel releases it when the descriptor closes, so a process that dies
// never leaves it held.
class RecoveryLock
{
public:
    // Waits until no other process holds the lock. Needs root.
    static Outcome<RecoveryLock> acquire(const std::string& path = kRecoveryLockPath);

    RecoveryLock(RecoveryLock&& other) noexcept;
    RecoveryLock& operator=(RecoveryLock&& other) noexcept;
    RecoveryLock(const RecoveryLock&) = delete;
    RecoveryLock& operator=(const RecoveryLock&) = delete;
    ~RecoveryLock();

private:
    explicit RecoveryLock(int fd) : m_fd(fd) {}
    int m_fd = -1;
};

} // namespace tilanux::recovery
