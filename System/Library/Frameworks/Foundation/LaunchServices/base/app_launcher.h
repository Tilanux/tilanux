// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef TILANUX_BASE_APP_LAUNCHER_H_
#define TILANUX_BASE_APP_LAUNCHER_H_

#include <functional>
#include <string>
#include <vector>

#include "base/dbus.h"
#include "base/pending_calls.h"

namespace tilanux::base {
struct DesktopEntry;
} // namespace tilanux::base

namespace tilanux::base {

// Starts applications through org.tilanux.AppRuntime, or directly when it does
// not answer.
class ApplicationLauncher
{
public:
    using Done = std::function<void(bool started)>;
    using TokenSource = std::function<std::string()>;

    // `createToken`, when given, makes the activation token each start carries.
    explicit ApplicationLauncher(base::dbus::Connection *bus = base::dbus::Connection::session(),
                                 TokenSource createToken = {});

    void launch(const base::DesktopEntry &entry, const std::vector<std::string> &arguments = {},
                Done done = {}, std::string token = {});
    void launchCommand(const std::vector<std::string> &command, const std::string &workingDirectory,
                       const std::string &appId, Done done = {}, std::string token = {});
    void quitApplication(const std::string &appId);
    // For a bundle while nothing runs bundles: the file manager offers to
    // install what does.
    static void openInFileManager(const std::string &path);

    // Only desktop entries installed by the system can resolve these requests.
    void launchSystem(const std::string& id, const std::vector<std::string>& arguments = {},
                      Done done = {}, std::string token = {});

private:
    std::string newToken() const;

    base::dbus::Proxy m_runtime;
    TokenSource m_createToken;
    PendingCalls m_calls;
};

} // namespace tilanux::base

#endif // TILANUX_BASE_APP_LAUNCHER_H_
