// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "privacyservice.h"

#include "base/dbus.h"
#include "base/event_loop.h"
#include "base/logging.h"

// The udev rules test the files in here; systemd's StateDirectory creates it.
static constexpr char kStateDirectory[] = "/var/lib/tilanux-privacy";

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    tilanux::base::EventLoop loop;
    static const tilanux::base::LogCategory log("tilanux.privacy");

    PrivacyService service(kStateDirectory);

    tilanux::base::dbus::Connection *bus = tilanux::base::dbus::Connection::system(&loop);
    if (!bus || !service.exportTo(bus) || !bus->requestName("org.tilanux.Privacy")) {
        CF_WARNING(log) << "tilanux-privacy: cannot register on the system bus";
        return 1;
    }

    service.onIdle = [&loop] {
        loop.quit();
    };

    return loop.run();
}
