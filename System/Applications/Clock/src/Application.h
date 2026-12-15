// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/Signal.h"

#include <memory>
#include <string>
#include <vector>

namespace tilanux::base::dbus {
class Connection;
class Object;
}

namespace clockapp {

// Clock's alarm and activation requests on the session bus.
class App
{
public:
    static constexpr const char* kService = "org.tilanux.Clock";
    static constexpr const char* kPath = "/Clock";

    App();
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // The single instance's object, before its name is asked for.
    bool publish(tilanux::base::dbus::Connection* bus);

    // Another launch asked for the window; Clock opens no files.
    tilanux::base::Signal<const std::string&> activateRequested;
    // The alarm service's Repeat on a finished timer's notification.
    tilanux::base::Signal<const std::string&> repeatTimerRequested;

private:
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
};

} // namespace clockapp
