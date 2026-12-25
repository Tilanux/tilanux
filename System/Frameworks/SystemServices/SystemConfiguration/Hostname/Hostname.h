// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <string>

#include "base/DBus.h"
#include "base/Signal.h"

namespace tilanux::hostname {

// The system host name as org.freedesktop.hostname1 keeps it: the static host
// name /etc/hostname holds and the current one in use. Read when made, so the
// first frame can show it, and kept up to date from the service's
// PropertiesChanged. The Setup Assistant and System Settings share it, so the
// host name is set and validated the one way.
class Hostname
{
public:
    explicit Hostname(base::dbus::Connection* bus = base::dbus::Connection::system());
    ~Hostname();

    Hostname(const Hostname&) = delete;
    Hostname& operator=(const Hostname&) = delete;

    bool isAvailable() const { return m_available; }

    // The static host name /etc/hostname holds.
    std::string staticHostname() const;
    // The host name in use now, which a transient one may differ from.
    std::string hostname() const;

    // Validates the name with the shared tilanux::accounts::isValidHostName,
    // then asks the service to write it; the service may ask polkit first.
    // Reports to `done` with the error, empty on success. A name the client
    // rejects reports its reason without reaching the bus.
    void setStaticHostname(const std::string& name, std::function<void(const std::string& error)> done = {});

    // After any value changed.
    base::Signal<> changed;

private:
    template<typename T>
    T value(const char* name, const T& fallback) const;

    base::dbus::Proxy m_service;
    base::dbus::Match m_propertiesMatch;
    base::dbus::PendingCall m_hostnameCall;
    base::dbus::VariantMap m_values;
    bool m_available = false;
};

} // namespace tilanux::hostname
