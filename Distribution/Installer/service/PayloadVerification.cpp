// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "PayloadVerification.h"

#include "base/Hash.h"
#include "base/Strings.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <memory>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>

namespace strings = tilanux::base::strings;
using tilanux::base::CryptographicHash;
using tilanux::base::dbus::UnixFd;

// What is read at a time while hashing the payload.
static constexpr size_t kReadSize = size_t(1) << 20;

static bool isLowerHex(std::string_view text, size_t length)
{
    return text.size() == length && std::all_of(text.begin(), text.end(), [](char c) {
               return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
           });
}

static bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}

static std::optional<uint64_t> byteCount(std::string_view text)
{
    if (text.empty() || text.front() == '0' || !std::all_of(text.begin(), text.end(), isDigit))
        return std::nullopt;
    // All digits by now: toNumber fails only on overflow.
    return strings::toNumber<uint64_t>(text);
}

static bool isPackageName(std::string_view text)
{
    const auto lowerOrDigit = [](char c) { return isDigit(c) || (c >= 'a' && c <= 'z'); };
    return text.size() >= 2 && lowerOrDigit(text.front())
            && std::all_of(text.begin(), text.end(),
                           [&](char c) { return lowerOrDigit(c) || c == '+' || c == '.' || c == '-'; });
}

static bool isPackageVersion(std::string_view text)
{
    return !text.empty() && isDigit(text.front()) && std::all_of(text.begin(), text.end(), [](char c) {
        return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '.' || c == '+' || c == '~'
                || c == ':' || c == '-';
    });
}

std::string parsePayloadManifest(std::string_view text, PayloadManifest& manifest)
{
    if (text.size() > kManifestMaximumSize)
        return "The payload manifest is too large.";
    if (text.find('\0') != std::string_view::npos || text.find('\r') != std::string_view::npos)
        return "The payload manifest contains a NUL or carriage-return character.";
    if (text.empty() || !text.ends_with('\n'))
        return "The payload manifest does not end with a line break.";

    std::map<std::string, std::string, std::less<>> values;
    text.remove_suffix(1);
    for (const std::string& line : strings::split(text, '\n')) {
        const size_t separator = line.find('=');
        if (line.empty() || separator == std::string::npos)
            return "The payload manifest has a line that is not key=value.";
        const std::string key = line.substr(0, separator);
        if (key != "sha256" && key != "bytes" && key != "kernel_package" && key != "kernel_version"
            && key != "revision")
            return "The payload manifest has an unknown key \"" + key + "\".";
        if (!values.emplace(key, line.substr(separator + 1)).second)
            return "The payload manifest has the key \"" + key + "\" more than once.";
    }
    for (const char* key : {"sha256", "bytes", "kernel_package", "kernel_version", "revision"}) {
        if (!values.contains(key))
            return std::string("The payload manifest has no \"") + key + "\".";
    }

    PayloadManifest parsed;
    parsed.sha256 = values["sha256"];
    if (!isLowerHex(parsed.sha256, 64))
        return "The payload manifest's sha256 is not 64 lower-case hexadecimal digits.";
    const std::optional<uint64_t> bytes = byteCount(values["bytes"]);
    if (!bytes)
        return "The payload manifest's bytes is not a positive decimal number.";
    parsed.bytes = *bytes;
    parsed.kernelPackage = values["kernel_package"];
    if (!isPackageName(parsed.kernelPackage))
        return "The payload manifest's kernel_package is not a package name.";
    parsed.kernelVersion = values["kernel_version"];
    if (!isPackageVersion(parsed.kernelVersion))
        return "The payload manifest's kernel_version is not a package version.";
    parsed.revision = values["revision"];
    if (!isLowerHex(parsed.revision, 40))
        return "The payload manifest's revision is not 40 lower-case hexadecimal digits.";
    manifest = std::move(parsed);
    return {};
}

std::string readPayloadManifest(const std::string& path, PayloadManifest& manifest)
{
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOCTTY);
    if (fd < 0)
        return "Cannot open the payload manifest " + path + ": " + std::strerror(errno);
    const UnixFd file = UnixFd::adopt(fd);
    struct stat status {};
    if (::fstat(file.fd(), &status) != 0)
        return "Cannot examine the payload manifest " + path + ": " + std::strerror(errno);
    if (!S_ISREG(status.st_mode))
        return "The payload manifest " + path + " is not a regular file.";

    // One byte more than allowed, so that a larger file is seen as such.
    std::string text(kManifestMaximumSize + 1, '\0');
    size_t length = 0;
    while (length < text.size()) {
        const ssize_t read = ::read(file.fd(), text.data() + length, text.size() - length);
        if (read < 0 && errno == EINTR)
            continue;
        if (read < 0)
            return "Cannot read the payload manifest " + path + ": " + std::strerror(errno);
        if (read == 0)
            break;
        length += size_t(read);
    }
    text.resize(length);
    return parsePayloadManifest(text, manifest);
}

std::string openPayload(const std::string& path, UnixFd& payload)
{
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOCTTY);
    if (fd < 0)
        return "Cannot open the system payload " + path + ": " + std::strerror(errno);
    UnixFd file = UnixFd::adopt(fd);
    struct stat status {};
    if (::fstat(file.fd(), &status) != 0)
        return "Cannot examine the system payload " + path + ": " + std::strerror(errno);
    if (!S_ISREG(status.st_mode))
        return "The system payload " + path + " is not a regular file.";
    payload = std::move(file);
    return {};
}

std::string verifyPayload(int fd, const PayloadManifest& manifest, const std::function<void(double)>& progress)
{
    if (manifest.bytes == 0)
        return "The payload manifest names an empty payload.";
    struct stat status {};
    if (::fstat(fd, &status) != 0)
        return std::string("Cannot examine the system payload: ") + std::strerror(errno);
    if (status.st_size < 0 || uint64_t(status.st_size) != manifest.bytes)
        return "The system payload is " + std::to_string(status.st_size) + " bytes long, not the "
                + std::to_string(manifest.bytes) + " its manifest names.";

    CryptographicHash hash(CryptographicHash::Algorithm::Sha256);
    const std::unique_ptr<char[]> buffer = std::make_unique<char[]>(kReadSize);
    uint64_t done = 0;
    uint64_t reported = 0;
    // manifest.bytes equals st_size by now, so it and every offset below fit
    // off_t, and manifest.bytes - done + 1 cannot overflow.
    for (;;) {
        // From the start whatever the descriptor's offset, and at most one
        // byte past the size the manifest names: a payload that grew while
        // being read is not the one named.
        const uint64_t wanted = std::min<uint64_t>(kReadSize, manifest.bytes - done + 1);
        const ssize_t read = ::pread(fd, buffer.get(), size_t(wanted), off_t(done));
        if (read < 0 && errno == EINTR)
            continue;
        if (read < 0)
            return std::string("Cannot read the system payload: ") + std::strerror(errno);
        if (read == 0)
            break;
        done += uint64_t(read);
        if (done > manifest.bytes)
            return "The system payload is longer than its manifest names.";
        hash.addData(buffer.get(), size_t(read));
        const double fraction = double(done) / double(manifest.bytes);
        const auto percent = uint64_t(fraction * 100);
        if (progress && percent > reported) {
            reported = percent;
            progress(fraction);
        }
    }
    if (done != manifest.bytes)
        return "The system payload ended after " + std::to_string(done) + " of the "
                + std::to_string(manifest.bytes) + " bytes its manifest names.";
    if (strings::toHex(hash.result()) != manifest.sha256)
        return "The system payload's SHA-256 differs from its manifest's.";
    return {};
}
