// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "FileOperationsService.h"

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/Locale.h"
#include "base/SessionLanguage.h"

#include <cstdio>

using namespace tilanux;

int main()
{
    base::Locale::setProcessLocale();
    i18n::setDomain("tilanux-filemanager");
    base::EventLoop loop;
    base::dbus::Connection *bus = base::dbus::Connection::session(&loop);
    if (!bus) {
        std::fprintf(stderr, "Cannot connect to the session D-Bus.\n");
        return 1;
    }

    base::SessionLanguage language(bus);
    FileOperationsService service(bus);
    if (!service.publish() || !bus->requestName("org.tilanux.FileOperations")) {
        std::fprintf(stderr, "Cannot own org.tilanux.FileOperations.\n");
        return 1;
    }

    return loop.run();
}
