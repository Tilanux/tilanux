// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once
#include "Installation/Protocol.h"
#include "base/DBus.h"
#include "base/I18n.h"
#include <nlohmann/json.hpp>

namespace tilanux::recovery {
class Installation {
public:
    using Json = nlohmann::json;
    using Connection = base::dbus::Connection;

    void connect(Connection *bus, std::function<void()> update)
    {
        changed = std::move(update);
        if (!bus)
            return;
        using namespace tilanux::installation;
        proxy = base::dbus::Proxy(bus, serviceName, servicePath, serviceName);
        signal = proxy.onSignal("Changed", [this](const base::dbus::Message &) { refresh(); });
        owner = bus->watchName(serviceName, [this](const std::string &name) {
            if (!name.empty()) {
                refresh();
                return;
            }
            status.reset();
            request.reset();
            failure = i18n::tr("Installation service unavailable. Inspect the disk again before retrying.");
            changed();
        });
        refresh();
    }

    template<typename... Args> void send(const char *method, const Args &...args)
    {
        if (!request.isNull())
            return;
        failure.clear();
        request = proxy.callAsync(method, [this](const base::dbus::Reply &reply) {
            auto done = std::move(request);
            if (reply.isError())
                failure = reply.error().message;
            refresh();
        }, args...);
    }

    void refresh()
    {
        status = proxy.callAsync("Status", [this](const base::dbus::Reply &reply) {
            std::string raw;
            if (reply.isError() || !reply.read(raw) || raw.size() > 4 * 1024 * 1024)
                failure = i18n::tr("Cannot read installation status.");
            else {
                auto value = Json::parse(raw, nullptr, false);
                if (value.is_object() && value.contains("stage") && value.contains("id"))
                    state = std::move(value);
            }
            changed();
        });
    }

    std::string stage() const { return state.at("stage"); }
    std::string id() const { return state.at("id"); }
    bool active() const { return !id().empty() && stage() != "targets"; }

    Json state{{"stage", "idle"}, {"id", ""}};
    std::string failure;
private:
    std::function<void()> changed;
    base::dbus::Proxy proxy;
    base::dbus::Match signal;
    base::dbus::NameWatch owner;
    base::dbus::PendingCall request, status;
};
} // namespace tilanux::recovery
