// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include "SetupState.h"

#include <array>
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <string_view>
#include <unistd.h>

namespace tilanux::setup {
namespace {

// A hint value never spans a line. Drop any control character so a crafted
// value cannot forge another key or corrupt the single-line format; the
// installer only ever passes plain locale and layout tags.
std::string sanitizeValue(std::string_view value)
{
    std::string out;
    out.reserve(value.size());
    for (char c : value) {
        if (static_cast<unsigned char>(c) >= 0x20)
            out.push_back(c);
    }
    return out;
}

// The optional body: one "key=value" line per non-empty hint. Language and
// keyboard only.
std::string serializeHints(const SetupHints& hints)
{
    std::string body;
    const std::string language = sanitizeValue(hints.language);
    const std::string keyboard = sanitizeValue(hints.keyboard);
    if (!language.empty())
        body += "language=" + language + "\n";
    if (!keyboard.empty())
        body += "keyboard=" + keyboard + "\n";
    return body;
}

std::error_code lastError()
{
    return std::error_code(errno, std::generic_category());
}

} // namespace

std::string SetupStateStatus::message() const
{
    if (ok())
        return {};
    if (m_context.empty())
        return m_code.message();
    return m_context + ": " + m_code.message();
}

std::string SetupPresenceStatus::message() const
{
    if (m_presence != SetupPresence::Unknown)
        return {};
    if (m_context.empty())
        return m_code.message();
    return m_context + ": " + m_code.message();
}

SetupState::SetupState(std::string path)
    : m_path(std::move(path))
{
}

SetupStateStatus SetupState::setPending(const SetupHints& hints)
{
    const std::filesystem::path path(m_path);
    const std::filesystem::path parent = path.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
        if (ec && !std::filesystem::is_directory(parent))
            return SetupStateStatus::failure("create " + parent.string(), ec);
    }

    // O_EXCL makes creation happen exactly once and race-safe: a second
    // creator, or a stale state already present, fails with EEXIST rather
    // than clobbering what is there. Mode 0600 keeps the body root-only;
    // umask can only clear further bits, never add any.
    const int fd = ::open(m_path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0)
        return SetupStateStatus::failure("create " + m_path, lastError());

    const std::string body = serializeHints(hints);
    const char* data = body.data();
    size_t remaining = body.size();
    while (remaining > 0) {
        const ssize_t written = ::write(fd, data, remaining);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            const std::error_code ec = lastError();
            ::close(fd);
            ::unlink(m_path.c_str()); // no partial state left behind
            return SetupStateStatus::failure("write " + m_path, ec);
        }
        data += written;
        remaining -= static_cast<size_t>(written);
    }

    if (::fsync(fd) != 0) {
        const std::error_code ec = lastError();
        ::close(fd);
        ::unlink(m_path.c_str());
        return SetupStateStatus::failure("fsync " + m_path, ec);
    }
    if (::close(fd) != 0)
        return SetupStateStatus::failure("close " + m_path, lastError());
    return SetupStateStatus::success();
}

SetupPresenceStatus SetupState::presence() const
{
    if (::access(m_path.c_str(), F_OK) == 0)
        return SetupPresenceStatus::pending();
    const std::error_code error = lastError();
    // ENOENT: the file, or a directory above it, does not exist. A
    // configured or upgraded system has no state file at all.
    if (error == std::errc::no_such_file_or_directory)
        return SetupPresenceStatus::notPending();
    return SetupPresenceStatus::unknown(m_path, error);
}

SetupStateStatus SetupState::clear()
{
    if (::unlink(m_path.c_str()) == 0)
        return SetupStateStatus::success();
    if (errno == ENOENT) // already cleared: setup is not pending
        return SetupStateStatus::success();
    return SetupStateStatus::failure("remove " + m_path, lastError());
}

SetupHints SetupState::hints() const
{
    SetupHints hints;
    std::ifstream in(m_path);
    if (!in.is_open())
        return hints;
    std::string line;
    while (std::getline(in, line)) {
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string_view key(line.data(), eq);
        std::string value = line.substr(eq + 1);
        if (key == "language")
            hints.language = std::move(value);
        else if (key == "keyboard")
            hints.keyboard = std::move(value);
    }
    return hints;
}

std::vector<std::string> hintEnvironment(const SetupHints& hints)
{
    std::vector<std::string> environment;
    const std::string language = sanitizeValue(hints.language);
    const std::string keyboard = sanitizeValue(hints.keyboard);
    if (!language.empty())
        environment.push_back(std::string(kLanguageHintVariable) + "=" + language);
    if (!keyboard.empty())
        environment.push_back(std::string(kKeyboardHintVariable) + "=" + keyboard);
    return environment;
}

SetupHints hintsFromEnvironment()
{
    const auto variable = [](const char* name) {
        const char* value = std::getenv(name);
        return value ? sanitizeValue(value) : std::string();
    };
    SetupHints hints;
    hints.language = variable(kLanguageHintVariable);
    hints.keyboard = variable(kKeyboardHintVariable);
    return hints;
}

} // namespace tilanux::setup
