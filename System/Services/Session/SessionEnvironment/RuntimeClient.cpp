// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "SessionEnvironment/RuntimeClient.h"

#include "base/Process.h"
#include "SessionEnvironment/DetachedCall.h"
#include "SessionEnvironment/LanguageEnvironment.h"
#include "SessionEnvironment/ProxySettings.h"

#include "base/DBus.h"

#include <chrono>

namespace tilanux::core::runtime {

static constexpr char kService[] = "org.tilanux.AppRuntime";
static constexpr char kPath[] = "/AppRuntime";

static base::dbus::Proxy appRuntime()
{
    base::dbus::Proxy proxy(base::dbus::Connection::session(), kService, kPath, kService);
    // A runtime that stops answering must not hold its caller for the bus's half minute.
    proxy.setTimeout(std::chrono::seconds(5));
    return proxy;
}

Environment applicationEnvironment(const std::string& activationToken)
{
    // A WAYLAND_SOCKET this process inherited is its own connection, and may
    // be a privileged one; nothing it launches may share it.
    Environment environment = processEnvironment();
    environment.erase("WAYLAND_SOCKET");
    environment.erase("XDG_ACTIVATION_TOKEN");
    if (!activationToken.empty())
        environment["XDG_ACTIVATION_TOKEN"] = activationToken;
    language::apply(environment);
    proxy::apply(environment);
    return environment;
}

void launchAutostart(const std::vector<std::string>& command)
{
    if (command.empty() || command.front().empty())
        return;
    auto* bus = base::dbus::Connection::session();
    const auto fallback = [command] {
        base::Process::startDetachedWithEnvironment(command, {}, environmentEntries(applicationEnvironment()));
    };
    if (!bus) {
        fallback();
        return;
    }
    auto call = bus->newMethodCall(kService, kPath, kService, "launchCommand");
    call.append(std::string(), command, std::string(), std::string());
    callDetached(bus, call, [fallback](const base::dbus::Reply& reply) {
        if (reply.error().name == "org.freedesktop.DBus.Error.ServiceUnknown"
            || reply.error().name == "org.freedesktop.DBus.Error.NameHasNoOwner")
            fallback();
    });
}

bool quitApplication(const std::string& appId)
{
    if (appId.empty())
        return false;

    return appRuntime().call("quitApplication", appId).value<bool>().value_or(false);
}

bool quitAll()
{
    return appRuntime().call("quitAll").value<bool>().value_or(false);
}

std::vector<std::string> runningApplications()
{
    return appRuntime().call("runningApplications").value<std::vector<std::string>>().value_or(std::vector<std::string>());
}

} // namespace tilanux::core::runtime
