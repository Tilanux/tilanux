// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#ifndef DBUSCALL_H
#define DBUSCALL_H

#include <functional>
#include <string>

#include "base/DBus.h"
#include "SessionEnvironment/DetachedCall.h"

namespace services {

// Calls without keeping the pending call: `done` runs once the answer came,
// however long the caller lives. Capture only what outlives the call.
template<typename... Args>
void callDetached(const tilanux::base::dbus::Proxy &proxy, const std::string &method,
                  std::function<void(const tilanux::base::dbus::Reply &)> done, const Args &...args)
{
    tilanux::base::dbus::Connection *connection = proxy.connection();
    tilanux::base::dbus::Message call;
    if (connection) {
        call = connection->newMethodCall(proxy.service(), proxy.path(), proxy.interface(), method);
        call.append(args...);
    }
    tilanux::core::callDetached(connection, call, std::move(done));
}

} // namespace services

#endif // DBUSCALL_H
