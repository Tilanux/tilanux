// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationClient.h"
#include "InstallerWindow.h"

#include "base/CommandLine.h"
#include "base/DBus.h"
#include "base/I18n.h"
#include "ui/Application.h"

#include <chrono>
#include <clocale>
#include <cstdio>
#include <filesystem>
#include <memory>

using namespace tilanux;

static const char* const kService = "org.tilanux.InstallerWindow";
static const char* const kPath = "/InstallerWindow";

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("Installs Tilanux from the live system.");
    parser.setApplicationVersion(INSTALLER_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"autostart", "Started with the session: only on a live system."});
    parser.process(argc, argv);
    // An installed system has no installer to show; it is not a desktop application.
    if (!std::filesystem::exists("/run/live/medium")) {
        if (parser.isSet("autostart"))
            return 0;
        std::setlocale(LC_ALL, "");
        i18n::setDomain("tilanux-installer");
        std::fprintf(stderr, "tilanux-installer: %s\n", i18n::tr("Tilanux can be installed only from the live system."));
        return 1;
    }

    ui::Application app(argc, argv);
    app.setApplicationId("tilanux-installer");
    i18n::setDomain("tilanux-installer");

    // One installer per live session: a second start asks the first to
    // show itself, which requests the installation presentation.
    base::dbus::Connection* bus = app.sessionBus();
    if (bus && !bus->requestName(kService)) {
        base::dbus::Proxy running(bus, kService, kPath, kService);
        running.setTimeout(std::chrono::milliseconds(1500));
        running.call("activateWindow");
        return 0;
    }

    InstallationClient client(base::dbus::Connection::system(), bus);
    InstallerWindow window(client);

    std::unique_ptr<base::dbus::Object> service;
    if (bus) {
        service = std::make_unique<base::dbus::Object>(bus, kPath, kService);
        service->addMethod("activateWindow", [&window] { window.requestInstallation(); });
        service->publish();
    }

    auto quit = app.quitRequested.connect([&window] { window.requestQuit(); });
    window.requestInstallation();
    return app.run();
}
