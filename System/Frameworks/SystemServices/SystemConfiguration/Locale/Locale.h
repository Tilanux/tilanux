// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/Signal.h"

namespace tilanux::locale {

// The system locale and keyboard: the locale variables (LANG and its
// per-category overrides) and the X11 keyboard the compositor reads for an
// account with no layout of its own. Read from org.freedesktop.locale1, which
// reports Debian's /etc/locale.conf and /etc/default/keyboard, when made, so
// the first frame can show them. Debian keeps locale1 read-only; the values
// are set through org.tilanux.Locales, which writes those files the Debian
// way and announces each change, after which they are read again. The Setup
// Assistant and System Settings share it, so the language and keyboard are
// set the one way.
class Locale
{
public:
    explicit Locale(base::dbus::Connection* bus = base::dbus::Connection::system());
    ~Locale();

    Locale(const Locale&) = delete;
    Locale& operator=(const Locale&) = delete;

    bool isAvailable() const { return m_available; }

    // The locale assignments, each "KEY=value" such as "LANG=en_US.UTF-8".
    std::vector<std::string> locale() const;
    // The value of a locale variable, "LANG" by default; empty when unset.
    std::string localeVariable(const std::string& name = "LANG") const;

    // The X11 keyboard: the layout, its variant, the model and the options,
    // as xkb names them, e.g. a layout of "us" or "de".
    std::string keyboardLayout() const;
    std::string keyboardVariant() const;
    std::string keyboardModel() const;
    std::string keyboardOptions() const;
    // The virtual-console keymap the X11 keyboard converts to.
    std::string consoleKeymap() const;

    // The service may ask polkit first. Each reports to `done` with the
    // error, empty on success; the values change once the service says so. A
    // request the client rejects reports its reason without reaching the bus.

    // Sets the whole locale; every entry must read "KEY=value" with a valid
    // variable name.
    void setLocale(const std::vector<std::string>& assignments,
                   std::function<void(const std::string& error)> done = {});
    // Sets LANG to the locale, such as "en_US.UTF-8", and drops the
    // per-category overrides, which the language step chooses whole.
    void setLanguage(const std::string& locale, std::function<void(const std::string& error)> done = {});
    // Sets the system keyboard's X11 layout and variant, which the compositor
    // reads. An empty or malformed layout is refused.
    void setKeyboardLayout(const std::string& layout, const std::string& variant = {},
                           std::function<void(const std::string& error)> done = {});

    // After any value changed.
    base::Signal<> changed;

private:
    template<typename T>
    T value(const char* name, const T& fallback) const;
    void reload();

    base::dbus::Proxy m_service;
    base::dbus::Proxy m_configuration;
    base::dbus::Match m_propertiesMatch;
    base::dbus::Match m_configurationMatch;
    base::dbus::PendingCall m_reloadCall;
    base::dbus::PendingCall m_localeCall;
    base::dbus::PendingCall m_keyboardCall;
    base::dbus::VariantMap m_values;
    bool m_available = false;
};

} // namespace tilanux::locale
