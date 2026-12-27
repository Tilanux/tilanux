// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "auth/GreetdBackend.h"
#include "runtime/MainLoop.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

using tilanux::i18n::tr;

namespace tilanux::auth {

namespace {

base::json::Value stringArray(const std::vector<std::string> &strings)
{
    base::json::Value::Array array;
    for (const std::string &string : strings)
        array.emplace_back(string);
    return base::json::Value(std::move(array));
}

// A JSON string as base::json writes one. `out` has room reserved for the
// longest escaping, so appending never moves what it already holds.
void appendJsonString(std::string &out, std::string_view text)
{
    out += '"';
    for (const char c : text) {
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                char escape[8];
                std::snprintf(escape, sizeof(escape), "\\u%04x", unsigned(static_cast<unsigned char>(c)));
                out += escape;
                explicit_bzero(escape, sizeof(escape));
            } else {
                out += c;
            }
        }
    }
    out += '"';
}

} // namespace

GreetdBackend::GreetdBackend(std::string socketPath)
    : m_loop(*core::mainLoop())
    , m_socketPath(std::move(socketPath))
    , m_timeout(&m_loop)
{
    m_timeout.setSingleShot(true);
    m_timeout.onTimeout = [this] {
        closeSocket();
        fail();
    };
}

GreetdBackend::~GreetdBackend()
{
    if (m_sessionOpen && m_phase != Phase::Complete)
        send(base::json::Value::object({{"type", "cancel_session"}}));
    closeSocket();
}

void GreetdBackend::start()
{
    sockaddr_un address {};
    if (m_socketPath.empty() || m_socketPath.size() >= sizeof(address.sun_path)) {
        fail();
        return;
    }
    closeSocket();
    m_socket = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    address.sun_family = AF_UNIX;
    std::memcpy(address.sun_path, m_socketPath.c_str(), m_socketPath.size() + 1);
    if (m_socket < 0
        || connect(m_socket, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        closeSocket();
        fail();
        return;
    }
    m_watch = m_loop.watch(m_socket, EPOLLIN, [this](uint32_t events) {
        if (events & EPOLLOUT)
            flush();
        if (m_socket >= 0 && (events & (EPOLLIN | EPOLLHUP | EPOLLERR)))
            readResponses();
    });
}

void GreetdBackend::authenticate(const std::string &userName, Secret secret)
{
    if (m_phase == Phase::Authenticating || m_phase == Phase::Starting
        || m_phase == Phase::Complete)
        return;
    if (userName.empty() || secret.isEmpty() || m_socket < 0) {
        fail();
        return;
    }
    m_userName = userName;
    m_pending = std::move(secret);
    m_retry = true;
    if (m_phase == Phase::Cancelling)
        return;
    if (m_sessionOpen) {
        m_phase = Phase::Cancelling;
        send(base::json::Value::object({{"type", "cancel_session"}}));
    } else {
        createSession();
    }
}

void GreetdBackend::createSession()
{
    m_retry = false;
    m_sessionOpen = true;
    m_phase = Phase::Authenticating;
    send(base::json::Value::object({{"type", "create_session"}, {"username", m_userName}}));
}

void GreetdBackend::reset()
{
    m_pending.clear();
    m_retry = false;
    if (m_phase == Phase::Idle && m_sessionOpen) {
        m_phase = Phase::Cancelling;
        send(base::json::Value::object({{"type", "cancel_session"}}));
    }
}

void GreetdBackend::send(const base::json::Value &request)
{
    if (m_socket < 0) {
        fail();
        return;
    }
    std::string payload = request.serialize();
    const uint32_t length = uint32_t(payload.size());
    queue(std::string_view(reinterpret_cast<const char *>(&length), sizeof(length)));
    queue(payload);
    wipeString(payload);
    flush();
    m_timeout.start(std::chrono::milliseconds(30000));
}

void GreetdBackend::sendSecret()
{
    if (m_socket < 0) {
        fail();
        return;
    }
    static constexpr std::string_view kPrefix = "{\"response\":";
    static constexpr std::string_view kSuffix = ",\"type\":\"post_auth_message_response\"}";
    // Reserved for six bytes a character, the longest escape, so the frame
    // is written into one allocation that is wiped below.
    std::string frame;
    frame.reserve(sizeof(uint32_t) + kPrefix.size() + 2 + 6 * m_pending.size() + kSuffix.size());
    frame.append(sizeof(uint32_t), '\0');
    frame += kPrefix;
    appendJsonString(frame, std::string_view(m_pending.constData(), m_pending.size()));
    frame += kSuffix;
    m_pending.clear();
    const uint32_t length = uint32_t(frame.size() - sizeof(uint32_t));
    std::memcpy(frame.data(), &length, sizeof(length));
    queue(frame);
    wipeString(frame);
    flush();
    m_timeout.start(std::chrono::milliseconds(30000));
}

void GreetdBackend::queue(std::string_view frame)
{
    // Grown into new storage by hand: a string that reallocates itself frees
    // the old storage with whatever secret it held.
    if (m_output.size() + frame.size() > m_output.capacity()) {
        std::string grown;
        grown.reserve(std::max(2 * m_output.capacity(), m_output.size() + frame.size()));
        grown.append(m_output);
        wipeString(m_output);
        m_output.swap(grown);
    }
    m_output.append(frame);
}

void GreetdBackend::clearOutput()
{
    wipeString(m_output);
    m_outputSent = 0;
}

void GreetdBackend::flush()
{
    while (m_outputSent < m_output.size() && m_socket >= 0) {
        const ssize_t written = ::send(m_socket, m_output.data() + m_outputSent, m_output.size() - m_outputSent,
                                       MSG_NOSIGNAL);
        if (written < 0 && errno == EINTR)
            continue;
        if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            break;
        if (written <= 0) {
            closeSocket();
            fail();
            return;
        }
        m_outputSent += size_t(written);
    }
    // Sent whole: the bytes, a secret among them perhaps, are wiped in place.
    if (m_outputSent == m_output.size())
        clearOutput();
    if (m_socket >= 0)
        m_loop.setWatchEvents(m_watch, m_output.empty() ? EPOLLIN : EPOLLIN | EPOLLOUT);
}

void GreetdBackend::readResponses()
{
    char chunk[4096];
    bool peerClosed = false;
    while (m_socket >= 0) {
        const ssize_t received = recv(m_socket, chunk, sizeof(chunk), 0);
        if (received < 0 && errno == EINTR)
            continue;
        if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            break;
        if (received == 0) {
            peerClosed = true;
            break;
        }
        if (received < 0) {
            closeSocket();
            fail();
            return;
        }
        m_buffer.append(chunk, size_t(received));
    }
    // Responses that arrived before the display manager closed the socket
    // are its answers, the last one perhaps the started session's success;
    // they are handled before the closure ends the conversation.
    while (m_buffer.size() >= 4) {
        uint32_t length;
        memcpy(&length, m_buffer.data(), 4);
        if (length > 65536) {
            closeSocket();
            fail();
            return;
        }
        if (m_buffer.size() < 4 + size_t(length))
            break;
        const std::optional<base::json::Value> document =
                base::json::Value::parse(std::string_view(m_buffer).substr(4, length));
        m_buffer.erase(0, 4 + size_t(length));
        m_timeout.stop();
        if (!document || !document->isObject()) {
            if (peerClosed)
                closeSocket();
            fail();
            return;
        }
        handleResponse(*document);
    }
    if (peerClosed && m_socket >= 0) {
        closeSocket();
        // A closure after the session started ends nothing: fail() leaves
        // a complete conversation complete.
        fail();
    }
}

void GreetdBackend::handleResponse(const base::json::Value &response)
{
    const std::string type = response["type"].toString();
    if (type == "error") {
        fail();
        return;
    }
    if (type == "success") {
        if (m_phase == Phase::Cancelling) {
            m_sessionOpen = false;
            m_phase = Phase::Idle;
            if (m_retry)
                createSession();
        } else if (m_phase == Phase::Authenticating) {
            m_pending.clear();
            m_phase = Phase::Starting;
            // The command and environment are for greetd; tilanux-dm starts
            // the session its id names and sets the environment itself.
            base::json::Value start = base::json::Value::object(
                    {{"cmd",
                      stringArray(m_session.command.empty()
                                          ? std::vector<std::string> {"tilanux-session"}
                                          : m_session.command)},
                     {"env", stringArray(m_session.environment)}});
            if (!m_session.id.empty())
                start.insert("session", m_session.id);
            start.insert("type", "start_session");
            send(start);
        } else if (m_phase == Phase::Starting) {
            m_phase = Phase::Complete;
            succeeded();
        }
        return;
    }
    if (type != "auth_message" || m_phase != Phase::Authenticating) {
        fail();
        return;
    }
    const std::string kind = response["auth_message_type"].toString();
    base::json::Value answer;
    if (kind == "secret" && !m_pending.isEmpty()) {
        sendSecret();
        return;
    }
    if (kind == "visible") {
        answer = m_userName;
    } else if (kind != "info" && kind != "error") {
        fail();
        return;
    }
    send(base::json::Value::object(
            {{"response", std::move(answer)}, {"type", "post_auth_message_response"}}));
}

void GreetdBackend::closeSocket()
{
    if (m_watch)
        m_loop.unwatch(std::exchange(m_watch, 0));
    if (m_socket >= 0)
        close(std::exchange(m_socket, -1));
    clearOutput();
}

void GreetdBackend::fail()
{
    m_timeout.stop();
    m_pending.clear();
    m_retry = false;
    if (m_phase == Phase::Complete)
        return;
    m_phase = Phase::Idle;
    failed(tr("Sign-in failed"));
}

} // namespace tilanux::auth
