// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Application.h"
#include "Urls.h"
#include "views/MainWindow.h"
#include "views/Widgets.h"

#include "base/CommandLine.h"
#include "base/DBus.h"
#include "base/I18n.h"
#include "base/Paths.h"
#include "ui/Application.h"

#include <chrono>
#include <filesystem>

using namespace tilanux;
using namespace std::chrono_literals;

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("Tilanux Video Player");
    parser.setApplicationVersion(VIDEO_PLAYER_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("files", "Files or URLs to play.", "[files...]");
    parser.process(argc, argv);

    ui::Application app(argc, argv, "tilanux-video-player");
    views::registerGlyphs();

    std::error_code error;
    const std::string directory = std::filesystem::current_path(error).string();
    std::vector<std::string> arguments;
    for (const std::string& argument : parser.positionalArguments())
        arguments.push_back(urls::fromUserInput(argument, directory, true));

    // The object goes up before the name, so a second launch that finds the
    // name always finds someone to hand its files to.
    Application application(base::paths::tilanuxConfig("video-player"));
    base::dbus::Connection* bus = app.sessionBus();
    if (bus) {
        application.publish(bus);
        if (!bus->requestName(Application::kService)) {
            base::dbus::Proxy running(bus, Application::kService, Application::kPath, Application::kService);
            running.setTimeout(3s);
            // A player that does not answer gets a window of our own instead.
            if (!running.call("open", arguments, app.takeActivationToken()).isError())
                return 0;
        }
    }

    for (const std::string& url : arguments) {
        std::error_code fileError;
        if (urls::isLocalFile(url) && std::filesystem::is_regular_file(urls::toLocalFile(url), fileError)
                && !Application::isSubtitle(url)) {
            application.setLaunchVideoSize(Player::probeVideoSize(url, 1000ms));
            break;
        }
    }

    MainWindow window(application);
    window.show();
    if (!arguments.empty())
        application.open(arguments);
    return app.run();
}
