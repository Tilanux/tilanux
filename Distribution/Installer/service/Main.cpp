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
    parser.setApplicationDescription("Installs the live system on a disk, for tilanux-installer.");
    parser.addHelpOption();
    parser.addOption({"squashfs", "The live system image.", "file"});
    parser.addOption({"medium", "The live medium, with the boot loader packages.", "directory"});
    parser.addOption({"test-disk", "Offer only this disk, such as a loop device; for tests.", "device"});
    parser.addOption({"no-nvram", "Leave the firmware's boot entries alone."});
    parser.process(argc, argv);

    tilanux::base::EventLoop loop;
    static const tilanux::base::LogCategory log("tilanux.installer");

    InstallationRequestHandler::Settings settings;
    if (parser.isSet("squashfs"))
        settings.paths.squashfs = parser.value("squashfs");
    if (parser.isSet("medium"))
        settings.paths.medium = parser.value("medium");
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
