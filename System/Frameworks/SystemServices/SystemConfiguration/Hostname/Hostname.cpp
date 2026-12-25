// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/hostname/Hostname.h"

#include <chrono>
#include <cstdio>

#include "tilanux/accounts/AccountValidation.h"

using namespace tilanux::base;

namespace tilanux::hostname {

static constexpr const char* kService = "org.freedesktop.hostname1";
static constexpr const char* kPath = "/org/freedesktop/hostname1";
static constexpr const char* kInterface = "org.freedesktop.hostname1";

Hostname::Hostname(dbus::Connection* bus)
    : m_service(bus, kService, kPath, kInterface)
{
    if (!bus)
        return;
    // hostnamed only asks the polkit agent when the message allows it, and
    // the reply then waits for the password.
    m_service.setInteractiveAuthorizationAllowed(true);
    m_service.setTimeout(std::chrono::seconds(120));
    m_propertiesMatch = m_service.onPropertiesChanged(
            [this](const dbus::VariantMap& changedValues, const std::vector<std::string>&) {
                for (const auto& [name, value] : changedValues)
                    m_values[name] = value;
                changed.emit();
            });
    if (const dbus::Reply reply = m_service.getAll(); !reply.isError()) {
        m_values = reply.value<dbus::VariantMap>().value_or(dbus::VariantMap());
        m_available = true;
    }
}

Hostname::~Hostname() = default;

template<typename T>
T Hostname::value(const char* name, const T& fallback) const
{
    const auto it = m_values.find(name);
    return it == m_values.end() ? fallback : it->second.value<T>(fallback);
}

std::string Hostname::staticHostname() const
{
    return value<std::string>("StaticHostname", {});
}

std::string Hostname::hostname() const
{
    return value<std::string>("Hostname", {});
}

void Hostname::setStaticHostname(const std::string& name, std::function<void(const std::string& error)> done)
{
    if (!accounts::isValidHostName(name)) {
        if (done)
            done("Invalid host name");
        return;
    }
    m_hostnameCall = m_service.callAsync("SetStaticHostname", [this, name, done](const dbus::Reply& reply) {
        if (reply.isError()) {
            fprintf(stderr, "Failed to set the host name: %s\n", reply.error().message.c_str());
        } else if (staticHostname() != name) {
            // PropertiesChanged says so too, but may come later than the reply.
            m_values["StaticHostname"] = name;
            changed.emit();
        }
        if (done)
            done(reply.isError() ? reply.error().message : std::string());
    }, name, true);
}

} // namespace tilanux::hostname
