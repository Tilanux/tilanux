// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/signal.h"

#include <memory>
#include <string>
#include <vector>

namespace tilanux::base::dbus {
class Connection;
class Object;
}

namespace clockapp {

// The running Clock on the session bus: the single instance's object and
// the running-application object the dock follows.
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
    void publish(tilanux::base::dbus::Connection* bus);
    // The dock's object, once the name is ours.
    void publishInstance(tilanux::base::dbus::Connection* bus);

    // Another launch asked for the window; Clock opens no files.
    tilanux::base::Signal<const std::string&> activateRequested;
    tilanux::base::Signal<> quitRequested;
    // The alarm service's Repeat on a finished timer's notification.
    tilanux::base::Signal<const std::string&> repeatTimerRequested;

private:
    std::unique_ptr<tilanux::base::dbus::Object> m_object;
    std::unique_ptr<tilanux::base::dbus::Object> m_instance;
};

} // namespace clockapp
