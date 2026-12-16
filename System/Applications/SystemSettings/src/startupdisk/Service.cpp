// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/Process.h"
#include "base/Timer.h"

#include <chrono>
#include <map>
#include <tuple>
#include <unistd.h>

using namespace tilanux::base;

int main()
{
    if (getuid() || geteuid())
        return 1;
    EventLoop loop;
    auto* bus = dbus::Connection::system(&loop);
    if (!bus)
        return 1;
    constexpr auto service = "org.tilanux.StartupDisk";
    dbus::Object object(bus, "/org/tilanux/StartupDisk", service);
    Timer idle;
    idle.setSingleShot(true);
    idle.setInterval(std::chrono::seconds(30));
    idle.onTimeout = [&] { loop.quit(); };
    bool busy = false;
    Process selection;
    selection.setOutputForwarded(true);
    dbus::PendingCall authorization;
    const auto add = [&](const char* method, std::string action) {
        object.addMethod(method, "", "", [&, action](dbus::MethodCall& call) {
            if (busy) {
                call.replyError("org.tilanux.StartupDisk.Busy", "Selection in progress");
                return;
            }
            idle.stop();
            busy = true;
            auto finish = [&, request = call](bool success) mutable {
                busy = false;
                idle.start();
                if (success)
                    request.reply();
                else
                    request.replyError("org.freedesktop.DBus.Error.Failed", "Startup selection was not saved");
            };
            auto check = bus->newMethodCall("org.freedesktop.PolicyKit1", "/org/freedesktop/PolicyKit1/Authority",
                                            "org.freedesktop.PolicyKit1.Authority", "CheckAuthorization");
            using Subject = std::tuple<std::string, dbus::VariantMap>;
            const Subject subject{"system-bus-name", {{"name", dbus::Variant(call.message().sender())}}};
            check.append(subject, std::string("org.tilanux.startupdisk.choose"),
                         std::map<std::string, std::string>(), uint32_t(1), std::string());
            authorization = bus->callAsync(check, [&, request = call, action, finish](const dbus::Reply& reply) mutable {
                std::tuple<bool, bool, std::map<std::string, std::string>> result;
                if (!reply.read(result) || !std::get<0>(result)) {
                    busy = false;
                    idle.start();
                    request.replyError("org.freedesktop.DBus.Error.AccessDenied", "Administrator required");
                    return;
                }
                selection.onFinished = [finish](int code, bool crashed) mutable { finish(!crashed && code == 0); };
                if (!selection.start("/usr/lib/tilanux/tilanux-deploy", {action}))
                    finish(false);
            }, std::chrono::seconds(120));
        });
    };
    add("Previous", "previous");
    add("Recovery", "recovery");
    add("Rollback", "rollback");
    add("RestoreDefault", "default");
    if (!object.publish() || !bus->requestName(service))
        return 1;
    idle.start();
    return loop.run();
}
