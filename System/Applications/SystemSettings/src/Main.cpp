// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <cstdio>
#include <string>

#include "base/DBus.h"
#include "base/I18n.h"
#include "ui/Application.h"
#include "window/Options.h"
#include "window/SettingsWindow.h"

using namespace tilanux;

static constexpr const char* kService = "org.tilanux.SettingsUI";
static constexpr const char* kPath = "/SettingsUI";

static void printHelp(const char* program)
{
    printf("Usage: %s [options]\n"
           "Tilanux Settings\n"
           "\n"
           "Options:\n"
           "  -h, --help                     Displays help on commandline options.\n"
           "  -m <module>                    Switch to module\n"
           "  --join-wifi <access point>     Join the Wi-Fi network of an access point\n"
           "  --mock-network                 Show sample network data\n"
           "  --mock-battery                 Show sample battery data\n"
           "  --mock-batteries               Show sample data of two batteries\n",
           program);
}

int main(int argc, char** argv)
{
    std::string module;
    // The menu bar's way to an enterprise network: the user name is asked for here.
    std::string accessPoint;
    settings::Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        const auto value = [&](const std::string& name, std::string& out) {
            if (argument == name) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "Missing value after '%s'.\n", argument.c_str());
                    exit(1);
                }
                out = argv[++i];
                return true;
            }
            if (argument.starts_with(name + "=")) {
                out = argument.substr(name.size() + 1);
                return true;
            }
            return false;
        };
        if (argument == "-h" || argument == "--help") {
            printHelp(argv[0]);
            return 0;
        } else if (value("-m", module) || value("--join-wifi", accessPoint)) {
        } else if (argument == "--mock-network") {
            options.mockNetwork = true;
        } else if (argument == "--mock-battery") {
            options.mockBattery = true;
        } else if (argument == "--mock-batteries") {
            options.mockBattery = true;
            options.mockExtraBattery = true;
        } else {
            fprintf(stderr, "Unknown option '%s'.\n", argument.c_str());
            return 1;
        }
    }
    settings::setOptions(options);

    ui::Application application(argc, argv, "tilanux-settings");

    // A running instance takes the request, and this process ends.
    base::dbus::Connection* bus = application.sessionBus();
    settings::SettingsWindow window;
    base::dbus::Object object(bus, kPath, kService);
    object.addMethod("switchToPage", [&window](const std::string& name, const std::string& token) {
        window.switchToPage(name, token);
    });
    object.addMethod("joinWifi", [&window](const std::string& name, const std::string& token) {
        window.joinWifi(name, token);
    });
    if (bus && !object.publish())
        return 1;
    if (bus && !bus->requestName(kService)) {
        base::dbus::Proxy existing(bus, kService, kPath, kService);
        const std::string token = application.takeActivationToken();
        const auto reply = accessPoint.empty() ? existing.call("switchToPage", module, token)
                                               : existing.call("joinWifi", accessPoint, token);
        return reply.isError() ? 1 : 0;
    }

    if (!accessPoint.empty())
        window.joinWifi(accessPoint);
    else if (!module.empty())
        window.switchToPage(module);
    return application.runSingleWindow(window.window());
}
