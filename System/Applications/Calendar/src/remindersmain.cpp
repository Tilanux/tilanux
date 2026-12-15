// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "calendarstore.h"
#include "reminderservice.h"

#include <base/dbus.h>
#include <base/event_loop.h>
#include <base/i18n.h>
#include <base/locale.h>
#include <base/session_language.h>


int main()
{
    tilanux::base::Locale::setProcessLocale();
    tilanux::i18n::setDomain("tilanux-calendar");
    tilanux::base::EventLoop loop;
    tilanux::base::dbus::Connection* bus = tilanux::base::dbus::Connection::session(&loop);
    if (!bus || !bus->requestName("org.tilanux.CalendarReminders"))
        return 0;

    tilanux::base::SessionLanguage language(bus);
    CalendarStore store;
    ReminderService service(&store, bus);

    // A wake from suspend checks at once rather than when the timer, which
    // stood still meanwhile, runs out.
    tilanux::base::dbus::Match sleep;
    if (tilanux::base::dbus::Connection* system = tilanux::base::dbus::Connection::system(&loop)) {
        tilanux::base::dbus::Proxy login(system, "org.freedesktop.login1", "/org/freedesktop/login1",
                                          "org.freedesktop.login1.Manager");
        sleep = login.onSignal("PrepareForSleep", [&service](const tilanux::base::dbus::Message& message) {
            bool sleeping = true;
            if (message.read(sleeping) && !sleeping)
                service.check();
        });
    }
    store.loadAsync();
    return loop.run();
}
