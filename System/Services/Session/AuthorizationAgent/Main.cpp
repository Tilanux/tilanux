// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "PolKitAgentListener.h"

#include "base/DBus.h"
#include "ui/Application.h"

int main(int argc, char *argv[])
{
    tilanux::ui::Application app(argc, argv);
    app.setApplicationId("tilanux-polkit-agent");

    PolKitAgentListener listener(tilanux::base::dbus::Connection::system());

    if (!listener.registerAgent("/org/tilanux/PolicyKit1/AuthenticationAgent"))
        return -1;

    return app.run();
}
