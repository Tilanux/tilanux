// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/DBus.h"

#include <map>
#include <memory>

class InhibitRequest;

class InhibitPortal
{
public:
    explicit InhibitPortal(tilanux::base::dbus::Connection *bus);
    ~InhibitPortal();

    bool publish();

private:
    friend class InhibitRequest;

    void inhibit(tilanux::base::dbus::MethodCall &call);
    // Destroys the request on the next loop turn.
    void deleteLater(InhibitRequest *request);

    tilanux::base::dbus::Connection *m_bus;
    tilanux::base::dbus::Object m_object;
    std::map<InhibitRequest *, std::unique_ptr<InhibitRequest>> m_requests;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};
