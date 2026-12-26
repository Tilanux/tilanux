// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "AtomicFile.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace tilanux::recovery {
namespace {

Failure systemFailure(const std::string& context, int error)
{
    return Failure{context + ": " + std::strerror(error)};
}

// The temporary file until it has been renamed over the target: closed and
// removed on every early return.
class PendingFile
{
public:
    PendingFile(int fd, std::string path) : m_fd(fd), m_path(std::move(path)) {}
    ~PendingFile()
    {
        if (m_fd >= 0)
            ::close(m_fd);
        if (!m_renamed)
            ::unlink(m_path.c_str());
    }
    PendingFile(const PendingFile&) = delete;
    PendingFile& operator=(const PendingFile&) = delete;

    int fd() const { return m_fd; }
    const std::string& path() const { return m_path; }

    // Closes the descriptor, reporting the error close(2) returns, which can
    // be the first sign of a failed write-back.
    int close()
    {
        const int result = ::close(m_fd);
        m_fd = -1;
        return result;
    }
    void markRenamed() { m_renamed = true; }

private:
    int m_fd;
    std::string m_path;
    bool m_renamed = false;
};

bool writeAll(int fd, std::string_view contents)
{
    while (!contents.empty()) {
        const ssize_t written = ::write(fd, contents.data(), contents.size());
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
            return false;
        contents.remove_prefix(size_t(written));
    }
    return true;
}

} // namespace

Status replaceFile(const std::string& path, std::string_view contents, mode_t mode, mode_t directoryMode)
{
    const std::string directory = std::filesystem::path(path).parent_path().string();
    if (directory.empty())
        return Failure{path + ": not an absolute file path"};

    if (::mkdir(directory.c_str(), directoryMode) == 0) {
        // mkdir(2) applies the umask; the directory gets exactly the mode.
        if (::chmod(directory.c_str(), directoryMode) != 0)
            return systemFailure("cannot set the mode of " + directory, errno);
    } else if (errno != EEXIST) {
        return systemFailure("cannot create " + directory, errno);
    }

    std::string temporary = path + ".XXXXXX";
    const int fd = ::mkostemp(temporary.data(), O_CLOEXEC);
    if (fd < 0)
        return systemFailure("cannot create a temporary file in " + directory, errno);
    PendingFile pending(fd, temporary);

    if (::fchmod(pending.fd(), mode) != 0)
        return systemFailure("cannot set the mode of " + pending.path(), errno);
    if (!writeAll(pending.fd(), contents))
        return systemFailure("cannot write " + pending.path(), errno);
    if (::fsync(pending.fd()) != 0)
        return systemFailure("cannot sync " + pending.path(), errno);
    if (pending.close() != 0)
        return systemFailure("cannot close " + pending.path(), errno);
    if (::rename(pending.path().c_str(), path.c_str()) != 0)
        return systemFailure("cannot replace " + path, errno);
    pending.markRenamed();

    // The rename itself is durable only once the directory is synced.
    const int directoryFd = ::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (directoryFd < 0)
        return systemFailure("cannot open " + directory, errno);
    const int synced = ::fsync(directoryFd);
    const int syncError = errno;
    ::close(directoryFd);
    if (synced != 0)
        return systemFailure("cannot sync " + directory, syncError);
    return Done{};
}

} // namespace tilanux::recovery
