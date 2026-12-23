// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef PROXYSERVICE_H
#define PROXYSERVICE_H

#include <map>
#include <string>

#include "base/DBus.h"
#include "base/FileWatcher.h"
#include "base/Timer.h"

// Follows org.gnome.system.proxy, which Tilanux Settings and third-party proxy clients write,
// and republishes it to the environment of D-Bus and systemd activated programs.
// Applications started by AppRuntime read the keyfile themselves at launch.
class ProxyService
{
public:
    explicit ProxyService(tilanux::base::dbus::Connection *session);
    ~ProxyService();

    ProxyService(const ProxyService &) = delete;
    ProxyService &operator=(const ProxyService &) = delete;

private:
    void reload();
    void publishEnvironment();

    tilanux::base::dbus::Connection *m_session;
    tilanux::base::FileWatch m_watch;
    tilanux::base::Timer m_reloadTimer;
    std::map<std::string, std::string> m_environment;
    bool m_environmentPublished = false;
};

#endif
