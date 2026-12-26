// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "TextFile.h"

#include "FileDescriptor.h"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace tilanux::recovery {

Outcome<std::optional<std::string>> readTextFile(const std::string& path, std::size_t maximumBytes)
{
    // O_NONBLOCK: a FIFO at `path` cannot stall the open; it is refused below.
    const FileDescriptor fd(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOCTTY | O_NONBLOCK));
    if (!fd.isValid()) {
        if (errno == ENOENT)
            return std::optional<std::string>{};
        return Failure{"cannot open " + path + ": " + std::strerror(errno)};
    }
    struct stat status{};
    if (::fstat(fd.get(), &status) != 0)
        return Failure{"cannot read " + path + ": " + std::strerror(errno)};
    if (!S_ISREG(status.st_mode))
        return Failure{path + " is not a regular file"};
    if (status.st_size < 0 || static_cast<unsigned long long>(status.st_size) > maximumBytes)
        return Failure{path + " is larger than " + std::to_string(maximumBytes) + " bytes"};

    std::string text;
    char buffer[65536];
    for (;;) {
        const ssize_t count = ::read(fd.get(), buffer, sizeof(buffer));
        if (count < 0) {
            if (errno == EINTR)
                continue;
            return Failure{"cannot read " + path + ": " + std::strerror(errno)};
        }
        if (count == 0)
            break;
        if (text.size() + static_cast<std::size_t>(count) > maximumBytes)
            return Failure{path + " is larger than " + std::to_string(maximumBytes) + " bytes"};
        text.append(buffer, static_cast<std::size_t>(count));
    }
    return std::optional<std::string>(std::move(text));
}

} // namespace tilanux::recovery
