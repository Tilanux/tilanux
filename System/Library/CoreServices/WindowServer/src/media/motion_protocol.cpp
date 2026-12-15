// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "media/motion_protocol.h"

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <sys/uio.h>

namespace tilanux::media::motion {

bool send(int socket, const Message &message, std::span<const int> fds)
{
    if (fds.size() > kMaxPlanes)
        return false;
    iovec vector {const_cast<Message *>(&message), sizeof(message)};
    msghdr header = {};
    header.msg_iov = &vector;
    header.msg_iovlen = 1;
    alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int) * kMaxPlanes)] = {};
    if (!fds.empty()) {
        header.msg_control = control;
        header.msg_controllen = CMSG_SPACE(sizeof(int) * fds.size());
        cmsghdr *rights = CMSG_FIRSTHDR(&header);
        rights->cmsg_level = SOL_SOCKET;
        rights->cmsg_type = SCM_RIGHTS;
        rights->cmsg_len = CMSG_LEN(sizeof(int) * fds.size());
        std::memcpy(CMSG_DATA(rights), fds.data(), sizeof(int) * fds.size());
    }
    ssize_t sent = 0;
    do {
        sent = ::sendmsg(socket, &header, MSG_NOSIGNAL);
    } while (sent < 0 && errno == EINTR);
    return sent == ssize_t(sizeof(message));
}

Receive receive(int socket, Message &message, std::vector<ScopedFd> &fds)
{
    Message incoming;
    iovec vector {&incoming, sizeof(incoming)};
    msghdr header = {};
    header.msg_iov = &vector;
    header.msg_iovlen = 1;
    alignas(cmsghdr) char control[CMSG_SPACE(sizeof(int) * kMaxPlanes)] = {};
    header.msg_control = control;
    header.msg_controllen = sizeof(control);
    ssize_t received = 0;
    do {
        received = ::recvmsg(socket, &header, MSG_CMSG_CLOEXEC | MSG_DONTWAIT);
    } while (received < 0 && errno == EINTR);
    if (received < 0)
        return errno == EAGAIN || errno == EWOULDBLOCK ? Receive::WouldBlock : Receive::Closed;
    if (received == 0)
        return Receive::Closed;

    // Every descriptor that arrived is owned from here, whatever the record.
    std::vector<ScopedFd> delivered;
    for (cmsghdr *rights = CMSG_FIRSTHDR(&header); rights; rights = CMSG_NXTHDR(&header, rights)) {
        if (rights->cmsg_level != SOL_SOCKET || rights->cmsg_type != SCM_RIGHTS)
            continue;
        const size_t count = (rights->cmsg_len - CMSG_LEN(0)) / sizeof(int);
        for (size_t i = 0; i < count; ++i) {
            int fd = -1;
            std::memcpy(&fd, CMSG_DATA(rights) + i * sizeof(int), sizeof(fd));
            delivered.emplace_back(fd);
        }
    }
    const bool truncated = (header.msg_flags & (MSG_TRUNC | MSG_CTRUNC)) != 0;
    if (truncated || received != ssize_t(sizeof(incoming)) || incoming.version != kVersion
        || delivered.size() > kMaxPlanes || incoming.planeCount > kMaxPlanes)
        return Receive::Invalid;
    message = incoming;
    for (ScopedFd &fd : delivered)
        fds.push_back(std::move(fd));
    return Receive::Message;
}

const char *describe(Failure failure)
{
    switch (failure) {
    case Failure::None:
        return "none";
    case Failure::Unreadable:
        return "the file cannot be read";
    case Failure::UnsupportedProfile:
        return "not the motion wallpaper profile";
    case Failure::NoHardwareDecoder:
        return "no hardware AV1 decoder on the render device";
    case Failure::NoImportableFormat:
        return "no layout both the decoder and the compositor support";
    case Failure::DecodeError:
        return "decoding failed";
    case Failure::ProtocolError:
        return "invalid message on the decoder socket";
    case Failure::PluginMissing:
        return "a required GStreamer element is not installed";
    case Failure::NegotiationFailed:
        return "the decoder did not negotiate DMA-BUF output";
    case Failure::InvalidFrame:
        return "a decoded frame without a usable plane layout";
    case Failure::ImportFailed:
        return "the compositor cannot import the decoded frame";
    case Failure::DecoderExited:
        return "the decoder process ended";
    }
    return "unknown";
}

} // namespace tilanux::media::motion
