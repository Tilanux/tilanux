// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "common/Recovery.h"
#include "base/DBus.h"

#include <functional>

class Backend
{
public:
    explicit Backend(tilanux::base::dbus::Connection* bus);
    void refresh();
    void begin(installer::Source source);
    void select(uint32_t index);
    void confirm(const std::string& consent, const std::string& user, const std::string& password);
    void cancel();
    void power(bool restart);

    installer::Stage stage = installer::Stage::Idle;
    std::string release;
    std::string message;
    std::vector<std::string> choices;
    std::string challenge;
    bool administrator = false;
    std::function<void()> changed;
    std::function<void(std::string)> failed;

private:
    template<typename... Args> void request(const char* method, const Args&... args);
    std::string m_job;
    tilanux::base::dbus::Proxy m_proxy;
    tilanux::base::dbus::Match m_changed;
    tilanux::base::dbus::NameWatch m_owner;
    tilanux::base::dbus::PendingCall m_request;
    tilanux::base::dbus::PendingCall m_status;
};
