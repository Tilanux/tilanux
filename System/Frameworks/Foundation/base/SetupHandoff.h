// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string.h>
#include <string_view>
#include <sys/socket.h>
#include <sys/types.h>

namespace tilanux::base::setup_handoff {

// The channel over which the Setup Assistant asks the Setup shell for the
// Session_Handoff of the account it created. The shell makes a SOCK_SEQPACKET
// socket pair, keeps one end and gives the assistant it starts the other as
// that program's only inherited descriptor (Process::kInheritedFd), named on
// its command line as --handoff-fd. The channel has no name, path or bus
// address: no process but the shell and the assistant it started holds an
// end of it, and the assistant does not pass its end on.
//
// One request, one reply, each a single message:
//
//   request  kRequest, the account name's length as a host-order uint32,
//            the account name, then the password: the rest of the message
//   reply    a ReplyStatus byte, then a UTF-8 description that never holds
//            the password
//
// The password is sent once. Every buffer here that held it is overwritten
// with explicit_bzero(3) before it is released.

inline constexpr char kHandoffFdOption[] = "handoff-fd";
inline constexpr char kRequest = 'H';
inline constexpr size_t kMaximumUserNameLength = 256;
inline constexpr size_t kMaximumPasswordLength = 4096;
inline constexpr size_t kRequestHeaderSize = 1 + sizeof(uint32_t);
inline constexpr size_t kMaximumRequestSize = kRequestHeaderSize + kMaximumUserNameLength + kMaximumPasswordLength;
inline constexpr size_t kMaximumReplySize = 1024;

enum class ReplyStatus : char {
    // The display manager authenticated the account and started its session.
    SessionStarted = 'S',
    // The handoff failed. When the request reached the display manager, it
    // shows the login screen in the setup session's place.
    Failed = 'F',
};

// [0] is the shell's end, [1] the assistant's. Both are close-on-exec and
// non-blocking; Process::setInheritedFd() gives [1] to the assistant alone.
inline bool createChannel(int (&fds)[2])
{
    return ::socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK, 0, fds) == 0;
}

namespace detail {

inline bool sendMessage(int fd, const char* data, size_t size)
{
    ssize_t sent;
    do {
        sent = ::send(fd, data, size, MSG_NOSIGNAL | MSG_DONTWAIT);
    } while (sent < 0 && errno == EINTR);
    if (sent < 0)
        return false;
    // A sequenced packet goes whole or not at all.
    if (size_t(sent) != size) {
        errno = EMSGSIZE;
        return false;
    }
    return true;
}

} // namespace detail

// Sends the request without blocking. The message is built in one buffer of
// exactly its size, which is wiped before this returns. False, with errno
// set, when the name or password is empty or too long, or the message was
// not sent.
inline bool sendRequest(int fd, std::string_view userName, std::string_view password)
{
    if (userName.empty() || userName.size() > kMaximumUserNameLength || password.empty()
        || password.size() > kMaximumPasswordLength) {
        errno = EINVAL;
        return false;
    }
    const size_t size = kRequestHeaderSize + userName.size() + password.size();
    const std::unique_ptr<char[]> message(new char[size]);
    message[0] = kRequest;
    const uint32_t length = uint32_t(userName.size());
    std::memcpy(message.get() + 1, &length, sizeof(length));
    std::memcpy(message.get() + kRequestHeaderSize, userName.data(), userName.size());
    std::memcpy(message.get() + kRequestHeaderSize + userName.size(), password.data(), password.size());
    const bool sent = detail::sendMessage(fd, message.get(), size);
    const int error = errno;
    explicit_bzero(message.get(), size);
    errno = error;
    return sent;
}

// A request's parts, viewing the message they were parsed from.
struct Request {
    std::string_view userName;
    std::string_view password;
};

// None for anything but a request as sendRequest() builds it: a non-empty
// name and password, each within its maximum.
inline std::optional<Request> parseRequest(std::string_view message)
{
    if (message.size() < kRequestHeaderSize || message.front() != kRequest)
        return std::nullopt;
    uint32_t length = 0;
    std::memcpy(&length, message.data() + 1, sizeof(length));
    const size_t body = message.size() - kRequestHeaderSize;
    if (length == 0 || length > kMaximumUserNameLength || body <= length)
        return std::nullopt;
    const std::string_view password = message.substr(kRequestHeaderSize + length);
    if (password.size() > kMaximumPasswordLength)
        return std::nullopt;
    return Request {message.substr(kRequestHeaderSize, length), password};
}

// Sends the reply without blocking; a description too long for a reply is
// cut at a character boundary.
inline bool sendReply(int fd, ReplyStatus status, std::string_view description)
{
    char message[kMaximumReplySize];
    size_t length = std::min(description.size(), kMaximumReplySize - 1);
    if (length < description.size()) {
        while (length > 0 && (static_cast<unsigned char>(description[length]) & 0xC0) == 0x80)
            --length;
    }
    message[0] = static_cast<char>(status);
    std::memcpy(message + 1, description.data(), length);
    return detail::sendMessage(fd, message, 1 + length);
}

struct Reply {
    ReplyStatus status = ReplyStatus::Failed;
    std::string description;
};

// None for a message that is not a reply.
inline std::optional<Reply> parseReply(std::string_view message)
{
    if (message.empty() || message.size() > kMaximumReplySize)
        return std::nullopt;
    const char status = message.front();
    if (status != static_cast<char>(ReplyStatus::SessionStarted) && status != static_cast<char>(ReplyStatus::Failed))
        return std::nullopt;
    return Reply {static_cast<ReplyStatus>(status), std::string(message.substr(1))};
}

} // namespace tilanux::base::setup_handoff
