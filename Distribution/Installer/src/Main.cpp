// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Backend.h"
#include "InstallerWindow.h"

#include "base/I18n.h"
#include "ui/Application.h"

#include <unistd.h>

using namespace tilanux;

int main(int argc, char** argv)
{
    if (argc != 1 || getuid() == 0 || access("/run/tilanux/recovery-session", F_OK))
        return 1;
    ui::Application app(argc, argv, "tilanux-installer");
    i18n::setDomain("tilanux-installer");
    auto* bus = app.sessionBus();
    auto* system = base::dbus::Connection::system();
    if (!bus || !system)
        return 1;
    Backend backend(system);
    InstallerWindow window(backend);
    constexpr auto service = "org.tilanux.Recovery";
    base::dbus::Object controller(bus, "/Recovery", service);
    controller.addMethod("Home", [&] { window.activate(); });
    controller.addMethod("DiskUtility", [&] { window.diskUtility(); });
    controller.addMethod("StartupDisk", [&] { window.startup(); });
    controller.addMethod("Terminal", [&] { window.terminal(); });
    controller.addMethod("Network", [&] { window.network(); });
    controller.addMethod("Diagnostics", [&] { window.diagnostics(); });
    controller.addMethod("Restart", [&] { window.power(true); });
    controller.addMethod("ShutDown", [&] { window.power(false); });
    if (!window.publishPreferences(bus) || !controller.publish() || !bus->requestName(service))
        return 1;
    window.activate();
    backend.refresh();
    return app.run();
}
