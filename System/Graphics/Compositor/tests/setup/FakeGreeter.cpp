// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Stands in for the display manager's greeter socket in the setup handoff
// test, in a process of its own so that no copy of the password it receives
// is in the test's. It inherits the listening socket as descriptor 3,
// accepts one connection and holds one greetd conversation:
//
//   fake-greeter <user> <account-password-file>
//
// It authenticates <user> with the password in the file, as PAM checks the
// account's own, and starts the session only when the handoff names the
// display manager's default session. Exit status:
//   0  the password authenticated and the session was started
//   1  the password was refused, and the conversation then cancelled
//   2+ the conversation was not what a handoff holds

#include "base/JSON.h"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <optional>
#include <poll.h>
#include <string>
#include <string.h>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

using tilanux::base::json::Value;

namespace {

constexpr int kListening = 3;
constexpr int kTimeoutMs = 30000;

bool waitReadable(int fd)
{
    pollfd entry {fd, POLLIN, 0};
    int ready;
    do {
        ready = ::poll(&entry, 1, kTimeoutMs);
    } while (ready < 0 && errno == EINTR);
    return ready > 0;
}

bool readExactly(int fd, char *data, size_t size)
{
    size_t done = 0;
    while (done < size) {
        if (!waitReadable(fd))
            return false;
        const ssize_t received = ::recv(fd, data + done, size - done, 0);
        if (received < 0 && (errno == EINTR || errno == EAGAIN))
            continue;
        if (received <= 0)
            return false;
        done += size_t(received);
    }
    return true;
}

std::optional<Value> receive(int fd)
{
    uint32_t length = 0;
    if (!readExactly(fd, reinterpret_cast<char *>(&length), sizeof(length)) || length == 0 || length > 65536)
        return std::nullopt;
    std::string body(length, '\0');
    if (!readExactly(fd, body.data(), body.size()))
        return std::nullopt;
    std::optional<Value> message = Value::parse(body);
    explicit_bzero(body.data(), body.size());
    if (!message || !message->isObject())
        return std::nullopt;
    return message;
}

bool sendMessage(int fd, const Value &message)
{
    const std::string data = message.serialize();
    const uint32_t length = uint32_t(data.size());
    std::string frame(reinterpret_cast<const char *>(&length), sizeof(length));
    frame += data;
    size_t sent = 0;
    while (sent < frame.size()) {
        const ssize_t result = ::send(fd, frame.data() + sent, frame.size() - sent, MSG_NOSIGNAL);
        if (result < 0 && errno == EINTR)
            continue;
        if (result <= 0)
            return false;
        sent += size_t(result);
    }
    return true;
}

std::optional<std::string> readPassword(const char *path)
{
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return std::nullopt;
    char buffer[4096];
    const ssize_t length = ::read(fd, buffer, sizeof(buffer));
    ::close(fd);
    if (length <= 0)
        return std::nullopt;
    std::string password(buffer, size_t(length));
    explicit_bzero(buffer, sizeof(buffer));
    return password;
}

int converse(int peer, const std::string &user, const std::string &password)
{
    const std::optional<Value> create = receive(peer);
    if (!create || (*create)["type"].toString() != "create_session")
        return 2;
    if ((*create)["username"].toString() != user) {
        sendMessage(peer, Value::object({{"type", "error"}, {"error_type", "error"}}));
        return 3;
    }
    if (!sendMessage(peer, Value::object({{"type", "auth_message"}, {"auth_message_type", "secret"},
                                          {"auth_message", "Password: "}})))
        return 4;
    const std::optional<Value> answer = receive(peer);
    if (!answer || (*answer)["type"].toString() != "post_auth_message_response")
        return 5;
    if ((*answer)["response"].toString() != password) {
        // As the display manager answers a failed PAM authentication; the
        // greeter then cancels the conversation.
        if (!sendMessage(peer, Value::object({{"type", "error"}, {"error_type", "auth_error"}})))
            return 6;
        const std::optional<Value> cancel = receive(peer);
        if (!cancel || (*cancel)["type"].toString() != "cancel_session")
            return 7;
        sendMessage(peer, Value::object({{"type", "success"}}));
        return 1;
    }
    if (!sendMessage(peer, Value::object({{"type", "success"}})))
        return 8;
    const std::optional<Value> start = receive(peer);
    if (!start || (*start)["type"].toString() != "start_session")
        return 9;
    // The display manager's default session, the only one it starts for
    // the setup session's handoff.
    if ((*start)["session"].toString() != "tilanux-wayland") {
        sendMessage(peer, Value::object({{"type", "error"}, {"error_type", "error"}}));
        return 10;
    }
    if (!sendMessage(peer, Value::object({{"type", "success"}})))
        return 11;
    return 0;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 3)
        return 20;
    std::optional<std::string> password = readPassword(argv[2]);
    if (!password)
        return 21;
    if (!waitReadable(kListening))
        return 22;
    const int peer = ::accept4(kListening, nullptr, nullptr, SOCK_CLOEXEC);
    if (peer < 0)
        return 23;
    // Blocking reads, each bounded by poll().
    const int flags = ::fcntl(peer, F_GETFL);
    if (flags < 0 || ::fcntl(peer, F_SETFL, flags & ~O_NONBLOCK) != 0)
        return 24;
    const int status = converse(peer, argv[1], *password);
    explicit_bzero(password->data(), password->size());
    ::close(peer);
    return status;
}
