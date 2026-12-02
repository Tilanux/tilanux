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
    titanium::base::Locale::setProcessLocale();
    titanium::i18n::setDomain("titanium-calendar");
    titanium::base::EventLoop loop;
    titanium::base::dbus::Connection* bus = titanium::base::dbus::Connection::session(&loop);
    if (!bus || !bus->requestName("org.titanium.CalendarReminders"))
        return 0;

    titanium::base::SessionLanguage language(bus);
    CalendarStore store;
    ReminderService service(&store, bus);

    // A wake from suspend checks at once rather than when the timer, which
    // stood still meanwhile, runs out.
    titanium::base::dbus::Match sleep;
    if (titanium::base::dbus::Connection* system = titanium::base::dbus::Connection::system(&loop)) {
        titanium::base::dbus::Proxy login(system, "org.freedesktop.login1", "/org/freedesktop/login1",
                                          "org.freedesktop.login1.Manager");
        sleep = login.onSignal("PrepareForSleep", [&service](const titanium::base::dbus::Message& message) {
            bool sleeping = true;
            if (message.read(sleeping) && !sleeping)
                service.check();
        });
    }
    store.loadAsync();
    return loop.run();
}
