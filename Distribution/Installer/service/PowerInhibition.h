// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/DBus.h"

// Keeps the machine from sleeping, for idleness or with the lid closed, while
// held: a logind block inhibitor, which goes with the process too.
class PowerInhibition
{
public:
    explicit PowerInhibition(tilanux::base::dbus::Connection* bus);

    PowerInhibition(const PowerInhibition&) = delete;
    PowerInhibition& operator=(const PowerInhibition&) = delete;

    void hold();
    void release();

    bool isHeld() const { return m_inhibitor.isValid(); }

private:
    tilanux::base::dbus::Proxy m_logind;
    tilanux::base::dbus::PendingCall m_inhibiting;
    tilanux::base::dbus::UnixFd m_inhibitor;
    bool m_wanted = false;
};
