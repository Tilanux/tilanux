// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ApplicationsFolderService.h"

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/Logging.h"

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    tilanux::base::EventLoop loop;
    static const tilanux::base::LogCategory log("tilanux.applicationsfolder");

    ApplicationsFolderService service;

    tilanux::base::dbus::Connection *bus = tilanux::base::dbus::Connection::system(&loop);
    if (!bus || !service.exportTo(bus) || !bus->requestName("org.tilanux.ApplicationsFolder")) {
        CF_WARNING(log) << "tilanux-applications-folder: cannot register on the system bus";
        return 1;
    }

    service.onIdle = [&loop] {
        loop.quit();
    };

    return loop.run();
}
