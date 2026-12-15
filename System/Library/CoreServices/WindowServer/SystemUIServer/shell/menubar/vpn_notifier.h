// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_MENUBAR_VPN_NOTIFIER_H_
#define TILANUX_SHELL_MENUBAR_VPN_NOTIFIER_H_

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "base/dbus.h"
#include "base/pending_calls.h"

namespace tilanux::shell {

class VpnNotifier
{
public:
    explicit VpnNotifier(base::dbus::Connection *bus);
    ~VpnNotifier();

    VpnNotifier(const VpnNotifier &) = delete;
    VpnNotifier &operator=(const VpnNotifier &) = delete;

    void vpnFailed(const std::string &name, const std::string &message);

    std::function<void()> openSettings;

private:
    base::dbus::Connection *m_bus;
    base::dbus::Proxy m_server;
    base::PendingCalls m_calls;
    std::vector<base::dbus::Match> m_matches;
    std::set<uint32_t> m_shown;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_MENUBAR_VPN_NOTIFIER_H_
