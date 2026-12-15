// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "CalendarModel.h"
#include "CalendarStore.h"
#include "ui/CalendarWindow.h"
#include "ui/Glyphs.h"

#include <base/CommandLine.h>
#include <base/DBus.h>
#include <base/I18n.h>
#include <base/URL.h>
#include <ui/Application.h>

#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dbus = tilanux::base::dbus;

int main(int argc, char** argv)
{
    tilanux::base::CommandLineParser parser;
    parser.setApplicationDescription("Tilanux Calendar");
    parser.setApplicationVersion(CALENDAR_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"date", "Show this day.", "YYYY-MM-DD"});
    parser.addPositionalArgument("files", "Calendar files to import.", "[FILE...]");
    parser.process(argc, argv);

    std::vector<std::string> files;
    for (const std::string& argument : parser.positionalArguments()) {
        // Local files as absolute paths, other URLs as they are.
        std::string path = argument;
        if (argument.find("://") != std::string::npos) {
            const std::optional<std::string> local = tilanux::base::url::toLocalFile(argument);
            if (!local) {
                files.push_back(argument);
                continue;
            }
            path = *local;
        }
        std::error_code error;
        files.push_back(std::filesystem::absolute(path, error).lexically_normal().string());
    }
    const std::string date = parser.value("date");

    tilanux::ui::Application application(argc, argv, "tilanux-calendar");

    dbus::Connection* bus = application.sessionBus();
    registerCalendarGlyphs();

    CalendarStore store;
    CalendarModel model(&store);
    using Request = std::pair<std::vector<std::string>, std::string>;
    std::vector<Request> pending;
    if (!files.empty() || !date.empty())
        pending.emplace_back(files, date);
    auto ready = model.readyChanged.connect([&] {
        if (!model.isReady())
            return;
        for (const auto& [paths, day] : std::exchange(pending, {}))
            model.open(paths, day);
    });
    std::unique_ptr<dbus::Object> object;
    if (bus) {
        object = std::make_unique<dbus::Object>(bus, "/Calendar", "org.tilanux.Calendar");
        object->addMethod("activateWindow", [&model] { model.activateWindow(); });
        object->addMethod("open", [&](const std::vector<std::string>& paths, const std::string& day) {
            if (model.isReady())
                model.open(paths, day);
            else
                pending.emplace_back(paths, day);
        });
        if (!object->publish())
            return 1;
        if (!bus->requestName("org.tilanux.Calendar")) {
            dbus::Proxy existing(bus, "org.tilanux.Calendar", "/Calendar", "org.tilanux.Calendar");
            existing.setTimeout(std::chrono::seconds(5));
            return existing.call("open", files, date).isError() ? 1 : 0;
        }
    }
    CalendarWindow window(&model);
    window.show();
    store.loadAsync();
    return application.run();
}
