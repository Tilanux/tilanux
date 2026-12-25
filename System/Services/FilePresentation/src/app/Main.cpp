// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "app/Service.h"
#include "core/Launcher.h"
#include "desktop/DesktopSurface.h"

#include "base/CommandLine.h"
#include "base/Timer.h"
#include "ui/Application.h"

#include <climits>
#include <cstdio>
#include <cstdlib>

using namespace tilanux;

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("File presentation services");
    parser.addHelpOption();
    parser.addOption({"dbus-activated", "Wait for a D-Bus file chooser or preview request"});
    parser.addOption({"daemon", "Keep running for the session"});
    // The session hands the daemon its trusted Wayland connection for the desktop.
    parser.addOption({"desktop-socket", "Show the desktop on this Wayland socket descriptor", "fd"});
    parser.addOption({"desktop-window", "Show the desktop in an ordinary window"});
    parser.process(argc, argv);

    // The session clears close-on-exec for the exec into this process only;
    // set again before anything can start a program that would inherit it.
    int desktopSocket = -1;
    if (parser.isSet("desktop-socket")) {
        const std::string value = parser.value("desktop-socket");
        char* end = nullptr;
        const long fd = std::strtol(value.c_str(), &end, 10);
        if (!value.empty() && *end == '\0' && fd >= 0 && fd <= INT_MAX && fm::launcher::keepFromChildren(int(fd)))
            desktopSocket = int(fd);
        else
            std::fprintf(stderr, "No desktop: %s is no open descriptor.\n", value.c_str());
    }

    const bool daemon = parser.isSet("daemon");
    const bool dbusActivated = parser.isSet("dbus-activated");

    ui::Application app(argc, argv, "tilanux-file-presentation");
    fm::Service service(app, daemon, dbusActivated);

    if (daemon) {
        service.startDaemon();
        if (desktopSocket >= 0) {
            if (service.desktop().connect(desktopSocket))
                service.desktop().follow();
            else
                std::fprintf(stderr, "No desktop: socket %d does not offer the shell interface.\n", desktopSocket);
        } else if (parser.isSet("desktop-window")) {
            service.desktop().showWindow();
        }
        return app.run();
    }

    if (!service.registerServices())
        return dbusActivated ? EXIT_FAILURE : EXIT_SUCCESS;

    // Activation leaves the bus time to deliver the request after the names
    // are ours before the idle check can end the process.
    base::Timer activationGrace;
    activationGrace.setSingleShot(true);
    activationGrace.onTimeout = [&service] { service.scheduleIdleCheck(); };
    activationGrace.start(std::chrono::seconds(10));

    const int code = app.run();
    return code ? code : service.exitCode();
}
