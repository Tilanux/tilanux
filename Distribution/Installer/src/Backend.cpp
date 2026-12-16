// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Backend.h"

#include "base/I18n.h"
#include "common/Installer.h"

#include <fcntl.h>
#include <unistd.h>

namespace dbus = tilanux::base::dbus;
using namespace installer;
using tilanux::i18n::tr;

Backend::Backend(dbus::Connection* bus)
    : m_proxy(bus, kService, kPath, kService)
{
    m_changed = m_proxy.onSignal("Changed", [this](const dbus::Message&) { refresh(); });
    m_owner = bus->watchName(kService, [this](const std::string& owner) {
        if (!owner.empty()) {
            refresh();
        } else {
            m_status.reset();
            m_request.reset();
            m_job.clear();
            if (failed)
                failed(tr("The installation service stopped. Reconnect to check the disk before retrying."));
        }
    });
}

void Backend::refresh()
{
    m_status = m_proxy.callAsync("Status", [this](const dbus::Reply& reply) {
        uint32_t state = 0;
        if (reply.isError() || !reply.read(m_job, state, release, message, choices, challenge, administrator)
            || state > uint32_t(Stage::Failed)) {
            m_job.clear();
            failed(tr("Cannot read the installation status."));
            return;
        }
        stage = Stage(state);
        changed();
    });
}

template<typename... Args> void Backend::request(const char* method, const Args&... args)
{
    if (!m_request.isNull())
        return;
    m_request = m_proxy.callAsync(method, [this](const dbus::Reply& reply) {
        dbus::PendingCall done = std::move(m_request);
        if (reply.isError())
            failed(reply.error().message);
        else
            refresh();
    }, args...);
}

void Backend::begin(Source source) { request("Begin", uint32_t(source)); }
void Backend::select(uint32_t index) { request("Select", m_job, index); }
void Backend::confirm(const std::string& consent, const std::string& user, const std::string& password)
{
    if (!administrator) {
        request("Confirm", m_job, consent);
        return;
    }
    int descriptors[2];
    if (!isValidUserName(user) || password.empty() || password.size() > 4096) {
        failed(tr("Enter an administrator name and password."));
        return;
    }
    if (pipe2(descriptors, O_NONBLOCK | O_CLOEXEC)) {
        failed(tr("Cannot open the authentication channel."));
        return;
    }
    const auto input = dbus::UnixFd::adopt(descriptors[0]);
    const auto written = write(descriptors[1], password.data(), password.size());
    close(descriptors[1]);
    if (written != static_cast<ssize_t>(password.size())) {
        failed(tr("Cannot send the administrator credential."));
        return;
    }
    request("Reinstall", m_job, consent, user, input);
}
void Backend::cancel() { request("Cancel", m_job); }
void Backend::power(bool restart) { request("Power", restart); }
