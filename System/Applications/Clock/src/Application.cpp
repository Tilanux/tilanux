// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Application.h"

#include "base/DBus.h"

namespace clockapp {

App::App() = default;

App::~App() = default;

bool App::publish(tilanux::base::dbus::Connection* bus)
{
    if (!bus)
        return false;
    m_object = std::make_unique<tilanux::base::dbus::Object>(bus, kPath, kService);
    m_object->addMethod(
        "open",
        [this](const std::vector<std::string>&, const std::string& activationToken) {
            activateRequested.emit(activationToken);
        },
        tilanux::base::dbus::ArgumentNames{{"paths", "activationToken"}, {}});
    // Only this process writes the alarms file, so the alarm service asks
    // here to start a finished timer again.
    m_object->addMethod(
        "RepeatTimer", [this](const std::string& id) { repeatTimerRequested.emit(id); },
        tilanux::base::dbus::ArgumentNames{{"id"}, {}});
    return m_object->publish();
}

} // namespace clockapp
