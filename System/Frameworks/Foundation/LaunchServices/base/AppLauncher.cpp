// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "base/AppLauncher.h"

#include <chrono>

#include "base/DesktopEntry.h"
#include "base/Process.h"
#include "base/File.h"

namespace tilanux::base {

// A runtime that stops answering must not hold a start for the bus's default
// timeout.
static constexpr std::chrono::seconds kRuntimeTimeout(5);

bool presentFiles(dbus::Connection* bus, FilePresentation presentation,
                  const std::vector<std::string>& uris, const std::string& startupId)
{
    if (!bus || uris.empty())
        return false;
    for (const auto& uri : uris) {
        if (uri.empty() || uri.find('\0') != std::string::npos)
            return false;
    }
    dbus::Proxy files(bus, "org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                      "org.freedesktop.FileManager1");
    return files.send(presentation == FilePresentation::OpenFolders ? "ShowFolders" : "ShowItems",
                      uris, startupId);
}

ApplicationLauncher::ApplicationLauncher(base::dbus::Connection *bus, TokenSource createToken)
    : m_runtime(bus, "org.tilanux.AppRuntime", "/AppRuntime", "org.tilanux.AppRuntime")
    , m_createToken(std::move(createToken))
{
    m_runtime.setTimeout(kRuntimeTimeout);
}

std::string ApplicationLauncher::newToken() const
{
    return m_createToken ? m_createToken() : std::string();
}

static bool startHere(const std::vector<std::string> &command, const std::string &workingDirectory,
                      const std::string &token)
{
    if (command.empty() || command.front().empty())
        return false;
    const std::vector<std::string> arguments(command.begin() + 1, command.end());
    const std::vector<std::string> environment = token.empty() ? std::vector<std::string>()
                                                               : std::vector<std::string> {"XDG_ACTIVATION_TOKEN=" + token};
    return base::Process::startDetached(command.front(), arguments, workingDirectory, environment) > 0;
}

void ApplicationLauncher::launch(const base::DesktopEntry &entry, const std::vector<std::string> &arguments,
                                 Done done, std::string token)
{
    const std::vector<std::string> command = entry.commandForArguments(arguments);
    const std::string workingDirectory = entry.workingDirectory;
    const std::string id = entry.id;
    if (token.empty())
        token = newToken();
    if (!m_runtime.isValid() || id.empty()) {
        launchCommand(command, workingDirectory, id, std::move(done), std::move(token));
        return;
    }

    m_calls.track([&](std::function<void()> finished) {
        return m_runtime.callAsync(
                "launchApplication",
                [this, command, workingDirectory, id, token, done, finished](const base::dbus::Reply &reply) {
                    finished();
                    if (reply.value<uint32_t>().value_or(0) != 0) {
                        if (done)
                            done(true);
                    } else if (reply.error().name == "org.freedesktop.DBus.Error.NoReply") {
                        if (done)
                            done(false);
                    } else {
                        launchCommand(command, workingDirectory, id, done, token);
                    }
                },
                id, arguments, token);
    });
}

void ApplicationLauncher::launchCommand(const std::vector<std::string> &command,
                                        const std::string &workingDirectory, const std::string &appId, Done done, std::string token)
{
    if (token.empty())
        token = newToken();
    if (command.empty() || command.front().empty()) {
        if (done)
            done(false);
        return;
    }
    if (!m_runtime.isValid()) {
        const bool started = startHere(command, workingDirectory, token);
        if (done)
            done(started);
        return;
    }

    m_calls.track([&](std::function<void()> finished) {
        return m_runtime.callAsync(
                "launchCommand",
                [this, command, workingDirectory, token, done, finished](const base::dbus::Reply &reply) {
                    finished();
                    const bool started = reply.value<uint32_t>().value_or(0) != 0
                                         || ((reply.error().name == "org.freedesktop.DBus.Error.ServiceUnknown"
                                              || reply.error().name == "org.freedesktop.DBus.Error.NameHasNoOwner")
                                             && startHere(command, workingDirectory, token));
                    if (done)
                        done(started);
                },
                appId, command, workingDirectory, token);
    });
}

void ApplicationLauncher::quitApplication(const std::string &appId)
{
    if (!appId.empty())
        m_runtime.send("quitApplication", appId);
}

void ApplicationLauncher::openInFileManager(const std::string &path)
{
    base::dbus::Connection *bus = base::dbus::Connection::session();
    if (!bus)
        return;
    base::dbus::Message message =
            bus->newMethodCall("org.tilanux.FileManager", "/FileManager", "org.tilanux.FileManager", "openFiles");
    message.append(std::vector<std::string>{path});
    bus->send(message);
}

void ApplicationLauncher::launchSystem(const std::string& id, const std::vector<std::string>& arguments,
                                        Done done, std::string token)
{
    if (id.empty() || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_")
                      != std::string::npos) {
        if (done)
            done(false);
        return;
    }
    const auto path = "/usr/share/applications/" + id + ".desktop";
    const auto data = file::read(path);
    const auto entry = data ? DesktopEntry::parse(id, path, *data) : std::nullopt;
    if (!entry || !entry->systemOwned()) {
        if (done)
            done(false);
        return;
    }
    std::vector<std::string> command{"/usr/bin/" + id};
    command.insert(command.end(), arguments.begin(), arguments.end());
    launchCommand(command, {}, id, std::move(done), std::move(token));
}

} // namespace tilanux::base
