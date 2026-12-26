// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Shells/Setup/AssistantHandoffChannel.h"

#include <cerrno>
#include <cstring>
#include <optional>
#include <string.h>
#include <string_view>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

#include "base/EventLoop.h"
#include "base/Logging.h"
#include "runtime/MainLoop.h"

namespace tilanux::shell {

namespace handoff = base::setup_handoff;

namespace {

const base::LogCategory cfSetup("tilanux.shell.setup");

} // namespace

bool AssistantHandoffChannel::receiveCredentials(int fd)
{
    const int on = 1;
    return ::setsockopt(fd, SOL_SOCKET, SO_PASSCRED, &on, sizeof(on)) == 0;
}

AssistantHandoffChannel::AssistantHandoffChannel(int fd, ProcessIdentity assistant, std::string executable)
    : m_loop(*core::mainLoop())
    , m_fd(fd)
    , m_assistant(assistant)
    , m_executable(std::move(executable))
{
    if (m_fd < 0)
        return;
    m_watch = m_loop.watch(m_fd, EPOLLIN, [this](uint32_t) { readRequests(); });
}

AssistantHandoffChannel::~AssistantHandoffChannel()
{
    m_weak.invalidateWeakPtrs();
    onRequest = {};
    close();
    explicit_bzero(m_message.data(), m_message.size());
}

void AssistantHandoffChannel::close()
{
    if (m_watch)
        m_loop.unwatch(std::exchange(m_watch, 0));
    if (m_fd >= 0)
        ::close(std::exchange(m_fd, -1));
    m_answering = false;
}

void AssistantHandoffChannel::readRequests()
{
    // A handler may destroy the channel; nothing touches it after that.
    const base::WeakPtr<AssistantHandoffChannel> self = m_weak.getWeakPtr();
    while (self && receive()) {
    }
}

bool AssistantHandoffChannel::isFromAssistant(const ucred &credentials) const
{
    return credentials.pid > 0 && uint32_t(credentials.pid) == m_assistant.pid && credentials.uid == ::geteuid()
            && m_assistant.isRunning() && runsExecutable(credentials.pid, m_executable.c_str());
}

void AssistantHandoffChannel::refuse(const char *reason)
{
    // Never the message: it may hold a password.
    CF_WARNING(cfSetup) << "Refused a session handoff request:" << reason;
    handoff::sendReply(m_fd, handoff::ReplyStatus::Failed, "The request was refused.");
}

bool AssistantHandoffChannel::receive()
{
    if (m_fd < 0)
        return false;
    iovec vector {m_message.data(), m_message.size()};
    // Room for the credentials and a few descriptors, which are closed: the
    // channel carries none.
    alignas(cmsghdr) char control[CMSG_SPACE(sizeof(ucred)) + CMSG_SPACE(4 * sizeof(int))];
    msghdr header {};
    header.msg_iov = &vector;
    header.msg_iovlen = 1;
    header.msg_control = control;
    header.msg_controllen = sizeof(control);
    const ssize_t received = ::recvmsg(m_fd, &header, MSG_DONTWAIT | MSG_CMSG_CLOEXEC);
    if (received < 0 && errno == EINTR)
        return true;
    if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
        return false;
    if (received <= 0) {
        // The assistant is gone, or the channel failed.
        close();
        return false;
    }

    std::optional<ucred> credentials;
    for (cmsghdr *message = CMSG_FIRSTHDR(&header); message; message = CMSG_NXTHDR(&header, message)) {
        if (message->cmsg_level != SOL_SOCKET)
            continue;
        if (message->cmsg_type == SCM_CREDENTIALS && message->cmsg_len == CMSG_LEN(sizeof(ucred))) {
            ucred value;
            std::memcpy(&value, CMSG_DATA(message), sizeof(value));
            credentials = value;
        } else if (message->cmsg_type == SCM_RIGHTS) {
            const size_t count = (message->cmsg_len - CMSG_LEN(0)) / sizeof(int);
            for (size_t index = 0; index < count; ++index) {
                int descriptor;
                std::memcpy(&descriptor, CMSG_DATA(message) + index * sizeof(int), sizeof(int));
                ::close(descriptor);
            }
        }
    }

    const size_t size = size_t(received);
    const bool verified = credentials && isFromAssistant(*credentials);
    const bool whole = !(header.msg_flags & (MSG_TRUNC | MSG_CTRUNC)) && size <= handoff::kMaximumRequestSize;
    std::optional<handoff::Request> request;
    if (verified && whole)
        request = handoff::parseRequest(std::string_view(m_message.data(), size));
    if (!verified || !request || m_answering || !onRequest) {
        explicit_bzero(m_message.data(), m_message.size());
        refuse(!verified        ? "not sent by the Setup Assistant the shell started"
                       : !request ? "not a handoff request"
                                  : "a request is being answered");
        return true;
    }
    std::string userName(request->userName);
    auth::Secret password(request->password);
    request.reset();
    explicit_bzero(m_message.data(), m_message.size());
    m_answering = true;
    onRequest(userName, std::move(password));
    return true;
}

void AssistantHandoffChannel::reply(handoff::ReplyStatus status, const std::string &description)
{
    if (!m_answering || m_fd < 0)
        return;
    m_answering = false;
    if (!handoff::sendReply(m_fd, status, description))
        CF_WARNING(cfSetup) << "Cannot answer the Setup Assistant's handoff request:" << std::strerror(errno);
}

} // namespace tilanux::shell
