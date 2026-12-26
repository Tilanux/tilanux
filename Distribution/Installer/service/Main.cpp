// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallationRequestHandler.h"

#include "base/CommandLine.h"
#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/Logging.h"

int main(int argc, char *argv[])
{
    tilanux::base::CommandLineParser parser;
    parser.setApplicationDescription("Installs the system payload on a disk, for tilanux-installer.");
    parser.addHelpOption();
    parser.addOption({"medium",
                      "The installation medium, with the system payload, its manifest and the boot loader packages.",
                      "directory"});
    parser.addOption({"squashfs", "The system payload, instead of the medium's.", "file"});
    parser.addOption({"manifest", "The system payload's manifest, instead of the medium's.", "file"});
    parser.addOption({"test-disk", "Offer only this disk, such as a loop device; for tests.", "device"});
    parser.addOption({"no-nvram", "Leave the firmware's boot entries alone."});
    parser.process(argc, argv);

    tilanux::base::EventLoop loop;
    static const tilanux::base::LogCategory log("tilanux.installer");

    InstallationRequestHandler::Settings settings;
    // Root's own configuration of the service: the payload and its manifest
    // are the medium's unless named here, and never a client's choice.
    if (parser.isSet("medium")) {
        settings.paths.medium = parser.value("medium");
        settings.paths.payload = settings.paths.medium + kPayloadOnMedium;
        settings.paths.manifest = settings.paths.medium + kManifestOnMedium;
    }
    if (parser.isSet("squashfs"))
        settings.paths.payload = parser.value("squashfs");
    if (parser.isSet("manifest"))
        settings.paths.manifest = parser.value("manifest");
    settings.testDisks = parser.values("test-disk");
    settings.paths.nvram = !parser.isSet("no-nvram");

    InstallationRequestHandler service(std::move(settings));

    tilanux::base::dbus::Connection *bus = tilanux::base::dbus::Connection::system(&loop);
    if (!bus || !service.exportTo(bus) || !bus->requestName(installer::kService)) {
        CF_WARNING(log) << "tilanux-installer-service: cannot register on the system bus";
        return 1;
    }

    service.onIdle = [&loop] {
        loop.quit();
    };

    return loop.run();
}
