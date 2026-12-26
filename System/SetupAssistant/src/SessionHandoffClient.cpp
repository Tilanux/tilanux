// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "SessionHandoffClient.h"

#include "base/EventLoop.h"
#include "base/I18n.h"

#include <cerrno>
#include <charconv>
#include <fcntl.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

using tilanux::i18n::tr;

namespace tilanux::setup {

namespace handoff = base::setup_handoff;

std::optional<int> SessionHandoffClient::adoptDescriptor(std::string_view text)
{
    int fd = -1;
    const char* end = text.data() + text.size();
    const auto [last, error] = std::from_chars(text.data(), end, fd);
    if (text.empty() || error != std::errc() || last != end || fd <= STDERR_FILENO)
        return std::nullopt;
    struct stat status {};
    if (::fstat(fd, &status) != 0 || !S_ISSOCK(status.st_mode))
        return std::nullopt;
    int type = 0;
    socklen_t length = sizeof(type);
    if (::getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &length) != 0 || type != SOCK_SEQPACKET)
        return std::nullopt;
    // Inherited without close-on-exec, which the assistant's end must have:
    // nothing it starts holds the channel.
    const int flags = ::fcntl(fd, F_GETFD);
    if (flags < 0 || ::fcntl(fd, F_SETFD, flags | FD_CLOEXEC) != 0)
        return std::nullopt;
    return fd;
}

SessionHandoffClient::SessionHandoffClient(base::EventLoop& loop, int fd)
    : m_loop(loop)
    , m_fd(fd)
{
}

SessionHandoffClient::~SessionHandoffClient()
{
    m_done = {};
    close();
}

void SessionHandoffClient::close()
{
    if (m_watch)
        m_loop.unwatch(std::exchange(m_watch, 0));
    if (m_fd >= 0)
        ::close(std::exchange(m_fd, -1));
}

bool SessionHandoffClient::request(std::string_view userName, std::string_view password, Done done)
{
    if (!isAvailable() || !done)
        return false;
    // The reply is awaited before the request goes, so none is missed.
    m_watch = m_loop.watch(m_fd, EPOLLIN, [this](uint32_t) { readReply(); });
    if (!m_watch)
        return false;
    if (!handoff::sendRequest(m_fd, userName, password)) {
        m_loop.unwatch(std::exchange(m_watch, 0));
        return false;
    }
    m_requested = true;
    m_done = std::move(done);
    return true;
}

void SessionHandoffClient::readReply()
{
    if (m_fd < 0)
        return;
    const ssize_t received = ::recv(m_fd, m_reply.data(), m_reply.size(), MSG_DONTWAIT | MSG_TRUNC);
    if (received < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
        return;
    if (received <= 0) {
        finish(false, tr("The setup session closed before it handed the session over."));
        return;
    }
    // MSG_TRUNC reports the whole message's size: one longer than any reply
    // is not a reply.
    std::optional<handoff::Reply> reply;
    if (size_t(received) <= handoff::kMaximumReplySize)
        reply = handoff::parseReply(std::string_view(m_reply.data(), size_t(received)));
    if (!reply) {
        finish(false, tr("The setup session answered with something that is not a reply."));
        return;
    }
    finish(reply->status == handoff::ReplyStatus::SessionStarted, reply->description);
}

void SessionHandoffClient::finish(bool sessionStarted, const std::string& description)
{
    // One answer ends the channel; nothing more is read.
    close();
    if (Done done = std::exchange(m_done, {}))
        done(sessionStarted, description);
}

} // namespace tilanux::setup
