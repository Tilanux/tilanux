// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include <unistd.h>

namespace tilanux::recovery {

// Sole owner of an open file descriptor; closes it when it goes. -1 is
// none, as open(2) reports a failure.
class FileDescriptor
{
public:
    explicit FileDescriptor(int fd) : m_fd(fd) {}
    ~FileDescriptor()
    {
        if (m_fd >= 0)
            ::close(m_fd);
    }
    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;

    bool isValid() const { return m_fd >= 0; }
    int get() const { return m_fd; }

private:
    int m_fd;
};

} // namespace tilanux::recovery
