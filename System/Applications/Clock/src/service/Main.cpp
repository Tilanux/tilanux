// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "alarms/TonePlayer.h"
#include "service/AlarmService.h"
#include "store/Store.h"

#include <base/DBus.h>
#include <base/EventLoop.h>
#include <base/I18n.h>
#include <base/Locale.h>
#include <base/SessionLanguage.h>

#include <string>
#include <vector>

namespace dbus = tilanux::base::dbus;

// tilanux-clock-alarms [data folder]: the folder is for tests and trial runs.
int main(int argc, char** argv)
{
    tilanux::base::Locale::setProcessLocale();
    tilanux::i18n::setDomain("tilanux-clock");
    tilanux::base::EventLoop loop;
    dbus::Connection* bus = dbus::Connection::session(&loop);
    if (!bus || !bus->requestName("org.tilanux.ClockAlarms"))
        return 0;

    tilanux::base::SessionLanguage language(bus);
    clockapp::ClockStore store(argc > 1 ? clockapp::clockstore::pathIn(argv[1]) : clockapp::clockstore::defaultPath());
    store.watch();
    clockapp::TonePlayer player;
    clockapp::AlarmService service(store, bus, player);

    // A wake from suspend checks at once rather than when the timer, which
    // stood still meanwhile, runs out.
    dbus::Match sleep;
    if (dbus::Connection* system = dbus::Connection::system(&loop)) {
        dbus::Proxy login(system, "org.freedesktop.login1", "/org/freedesktop/login1",
                          "org.freedesktop.login1.Manager");
        sleep = login.onSignal("PrepareForSleep", [&service](const dbus::Message& message) {
            bool sleeping = true;
            if (message.read(sleeping) && !sleeping)
                service.check();
        });
    }
    service.check();
    return loop.run();
}
