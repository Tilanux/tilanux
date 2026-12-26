// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Stands in for tilanux-setup-assistant in the setup handoff test. Started
// by the Setup shell's SetupAssistantProcess as the real assistant is, with
// --handoff-fd naming its end of the handoff channel, it sends one handoff
// request over the channel's wire format, as SessionHandoffClient does, and
// writes the reply it hears to "reply" in TILANUX_TEST_HANDOFF_DIRECTORY.
// The account name and password come from the files "user" and "password"
// there, so the password is never on a command line or in an environment.

#include "base/SetupHandoff.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

namespace handoff = tilanux::base::setup_handoff;

namespace {

bool filePath(char (&path)[4096], const char *directory, const char *name)
{
    const int length = std::snprintf(path, sizeof(path), "%s/%s", directory, name);
    return length > 0 && size_t(length) < sizeof(path);
}

// The length read into `buffer`, or -1.
ssize_t readFile(const char *directory, const char *name, char *buffer, size_t size)
{
    char path[4096];
    if (!filePath(path, directory, name))
        return -1;
    const int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return -1;
    size_t length = 0;
    while (length < size) {
        const ssize_t read = ::read(fd, buffer + length, size - length);
        if (read < 0 && errno == EINTR)
            continue;
        if (read < 0) {
            ::close(fd);
            return -1;
        }
        if (read == 0)
            break;
        length += size_t(read);
    }
    ::close(fd);
    return ssize_t(length);
}

bool writeFile(const char *directory, const char *name, const char *data, size_t size)
{
    char path[4096];
    if (!filePath(path, directory, name))
        return false;
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    size_t written = 0;
    while (written < size) {
        const ssize_t result = ::write(fd, data + written, size - written);
        if (result < 0 && errno == EINTR)
            continue;
        if (result <= 0) {
            ::close(fd);
            return false;
        }
        written += size_t(result);
    }
    return ::close(fd) == 0;
}

} // namespace

int main(int argc, char **argv)
{
    // The command line the Setup shell gives the assistant.
    char option[sizeof(handoff::kHandoffFdOption) + 2];
    std::snprintf(option, sizeof(option), "--%s", handoff::kHandoffFdOption);
    if (argc != 3 || std::strcmp(argv[1], option) != 0 || std::strcmp(argv[2], "3") != 0)
        return 10;
    const char *directory = std::getenv("TILANUX_TEST_HANDOFF_DIRECTORY");
    if (!directory)
        return 11;
    char user[handoff::kMaximumUserNameLength];
    char password[handoff::kMaximumPasswordLength];
    const ssize_t userLength = readFile(directory, "user", user, sizeof(user));
    const ssize_t passwordLength = readFile(directory, "password", password, sizeof(password));
    if (userLength <= 0 || passwordLength <= 0) {
        explicit_bzero(password, sizeof(password));
        return 12;
    }
    constexpr int fd = 3;
    const bool sent = handoff::sendRequest(fd, std::string_view(user, size_t(userLength)),
                                           std::string_view(password, size_t(passwordLength)));
    explicit_bzero(password, sizeof(password));
    if (!sent)
        return 13;

    pollfd channel {fd, POLLIN, 0};
    int ready;
    do {
        ready = ::poll(&channel, 1, 30000);
    } while (ready < 0 && errno == EINTR);
    if (ready <= 0)
        return 14;
    char reply[handoff::kMaximumReplySize + 1];
    ssize_t received;
    do {
        received = ::recv(fd, reply, sizeof(reply), 0);
    } while (received < 0 && errno == EINTR);
    if (received <= 0 || size_t(received) > handoff::kMaximumReplySize)
        return 15;
    if (!handoff::parseReply(std::string_view(reply, size_t(received))))
        return 16;
    return writeFile(directory, "reply", reply, size_t(received)) ? 0 : 17;
}
