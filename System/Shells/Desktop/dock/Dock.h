// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_DOCK_DOCK_H_
#define TILANUX_SHELL_DOCK_DOCK_H_

#include <functional>
#include <memory>
#include <string>

#include "base/DBus.h"
#include "base/Geometry.h"
#include "base/Signal.h"
#include "Shells/ApplicationTracking/RunningApplications.h"
#include "Shells/Desktop/dock/DockModel.h"
#include "Shells/Desktop/dock/DockSettings.h"
#include "Shells/Desktop/dock/MinimizedWindows.h"
#include "Shells/Desktop/dock/TrashMonitor.h"

namespace tilanux::shell {

// Exports org.tilanux.Dock at /Dock, through which Settings changes the dock's
// settings.
class Dock
{
public:
    // Everything must outlive the dock.
    Dock(base::dbus::Connection *bus, TaskManager &tasks, base::ApplicationLauncher &launcher, std::string settingsPath,
         std::unique_ptr<TrashMonitor> trash = {});
    ~Dock();

    Dock(const Dock &) = delete;
    Dock &operator=(const Dock &) = delete;

    bool registerService();

    DockModel &applications() { return m_applications; }
    RunningApplications &running() { return m_running; }
    DockSettings &settings() { return m_settings; }
    MinimizedWindows &minimizedWindows() { return m_minimizedWindows; }
    TrashMonitor &trash() { return *m_trash; }

    // Empty without a view.
    std::function<base::Rect()> primaryGeometry;
    void notifyPrimaryGeometryChanged();
    base::Signal<> primaryGeometryChanged;

private:
    base::dbus::Connection *m_bus;
    DockSettings m_settings;
    RunningApplications m_running;
    DockModel m_applications;
    MinimizedWindows m_minimizedWindows;
    std::unique_ptr<TrashMonitor> m_trash;
    std::unique_ptr<base::dbus::Object> m_object;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_DOCK_DOCK_H_
