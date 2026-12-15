// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/PendingCalls.h"

namespace tilanux::system {

class Notifications
{
public:
    explicit Notifications(base::dbus::Connection* session);
    // A nonzero ID acknowledges delivery. Destruction cancels pending callbacks.
    void post(const std::string& desktopEntry, const std::string& icon,
              const std::string& title, const std::string& body, int timeoutMs = -1,
              std::function<void(uint32_t)> delivered = {});

private:
    base::dbus::Proxy m_service;
    base::PendingCalls m_calls;
};

} // namespace tilanux::system
