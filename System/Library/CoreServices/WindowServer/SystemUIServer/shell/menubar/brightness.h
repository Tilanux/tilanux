// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_MENUBAR_BRIGHTNESS_H_
#define TILANUX_SHELL_MENUBAR_BRIGHTNESS_H_

#include <string>
#include <vector>

#include "base/dbus.h"
#include "base/signal.h"
#include "base/pending_calls.h"

namespace tilanux::shell {

class Brightness
{
public:
    explicit Brightness(base::dbus::Connection *bus = base::dbus::Connection::session());

    int value() const { return m_value; }
    bool isEnabled() const { return m_enabled; }
    void setValue(int value);

    base::Signal<> valueChanged;
    base::Signal<> enabledChanged;

private:
    void refresh();

    base::dbus::Proxy m_proxy;
    base::dbus::Match m_changed;
    base::dbus::NameWatch m_owner;
    base::PendingCalls m_calls;
    int m_value = 0;
    bool m_enabled = false;
};

class KeyboardBrightness
{
public:
    explicit KeyboardBrightness(base::dbus::Connection *bus = base::dbus::Connection::system());

    int value() const { return m_value; }
    int maximum() const { return m_maximum; }
    bool isAvailable() const { return m_maximum > 0; }
    void setValue(int value);

    base::Signal<> valueChanged;
    base::Signal<> maximumChanged;
    // The firmware's own hotkey changed it ("internal" source).
    base::Signal<> changedByFirmware;

private:
    void refresh();
    void onBrightnessChanged(int value, const std::string &source);

    base::dbus::Proxy m_proxy;
    base::dbus::Match m_changed;
    base::PendingCalls m_calls;
    int m_value = 0;
    int m_maximum = 0;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_MENUBAR_BRIGHTNESS_H_
