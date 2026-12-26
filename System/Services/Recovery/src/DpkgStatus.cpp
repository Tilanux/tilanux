// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "DpkgStatus.h"

#include "base/Hash.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace tilanux::recovery {
namespace {

// Closes the descriptor it owns.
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

    int get() const { return m_fd; }

private:
    int m_fd;
};

std::string lowerHex(std::string_view bytes)
{
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const char byte : bytes) {
        const auto value = static_cast<unsigned char>(byte);
        hex.push_back(kDigits[value >> 4]);
        hex.push_back(kDigits[value & 0x0f]);
    }
    return hex;
}

} // namespace

Outcome<std::string> dpkgStatusDigest(const std::string& path)
{
    const FileDescriptor file(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
    if (file.get() < 0)
        return Failure{"cannot open " + path + ": " + std::strerror(errno)};

    base::CryptographicHash hash(base::CryptographicHash::Algorithm::Sha256);
    std::array<char, 64 * 1024> buffer;
    while (true) {
        const ssize_t length = ::read(file.get(), buffer.data(), buffer.size());
        if (length < 0) {
            if (errno == EINTR)
                continue;
            return Failure{"cannot read " + path + ": " + std::strerror(errno)};
        }
        if (length == 0)
            break;
        hash.addData(buffer.data(), static_cast<size_t>(length));
    }
    return lowerHex(hash.result());
}

} // namespace tilanux::recovery
