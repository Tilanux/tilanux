// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Summary.h"

#include "base/DBus.h"
#include "base/I18n.h"
#include "ui/Application.h"
#include "ui/Keys.h"
#include "ui/Menu.h"
#include "ui/Window.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

int main(int argc, char** argv)
{
    Application application(argc, argv, "tilanux-system-information", "tilanux-settings");
    constexpr auto service = "org.tilanux.SystemInformation";
    constexpr auto path = "/SystemInformation";
    auto* bus = application.sessionBus();
    Menu menu;
    Window window;
    auto* appMenu = menu.addSubmenu(tr("System Information"));
    appMenu->setRole(MenuRole::Application);
    const auto close = appMenu->addItem(tr("Close"), [&application] { application.quit(); });
    appMenu->bindCommand(close, 'w', ControlModifier);
    window.setMainMenu(&menu);
    window.addShortcut(NoModifier, key::Escape, [&application] { application.quit(); });
    tilanux::base::dbus::Object object(bus, path, service);
    object.addMethod("activate", [&window](const std::string& token) { window.activate(token); });
    if (bus && !object.publish())
        return 1;
    if (bus && !bus->requestName(service)) {
        tilanux::base::dbus::Proxy existing(bus, service, path, service);
        return existing.call("activate", application.takeActivationToken()).isError() ? 1 : 0;
    }
    showSummary(window);
    return application.runSingleWindow(window);
}
