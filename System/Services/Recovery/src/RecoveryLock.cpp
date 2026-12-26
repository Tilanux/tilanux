// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "RecoveryLock.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace tilanux::recovery {

Outcome<RecoveryLock> RecoveryLock::acquire(const std::string& path)
{
    // O_NOFOLLOW: the lock is the file itself, never what a planted link
    // points to.
    const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return Failure{"cannot open the recovery lock " + path + ": " + std::strerror(errno)};
    RecoveryLock lock(fd);
    int result;
    do {
        result = ::flock(fd, LOCK_EX);
    } while (result != 0 && errno == EINTR);
    if (result != 0)
        return Failure{"cannot take the recovery lock " + path + ": " + std::strerror(errno)};
    return Outcome<RecoveryLock>(std::move(lock));
}

RecoveryLock::RecoveryLock(RecoveryLock&& other) noexcept : m_fd(std::exchange(other.m_fd, -1)) {}

RecoveryLock& RecoveryLock::operator=(RecoveryLock&& other) noexcept
{
    if (this != &other) {
        if (m_fd >= 0)
            ::close(m_fd);
        m_fd = std::exchange(other.m_fd, -1);
    }
    return *this;
}

RecoveryLock::~RecoveryLock()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

} // namespace tilanux::recovery
