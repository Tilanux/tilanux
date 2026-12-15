// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "base/DBus.h"

#include <cstdint>
#include <string>

class SettingsPortal
{
public:
    // `servicesConfig` is tilanux-services' settings file, read once for
    // the dark mode and the accent until the live values arrive.
    SettingsPortal(tilanux::base::dbus::Connection *bus, const std::string &servicesConfig);

    bool publish();

    uint32_t version() const { return 1; }

private:
    void readAll(tilanux::base::dbus::MethodCall &call) const;
    void read(tilanux::base::dbus::MethodCall &call) const;
    void setDarkMode(bool darkMode);
    void setAccentColor(int accentColor);
    // The accent as the settings standard spells it: "srgb(r,g,b)". Tilanux
    // Silver lightens in the dark appearance, so it follows the mode.
    std::string accentColorString() const;
    void refreshAppearance();

    tilanux::base::dbus::Connection *m_bus;
    tilanux::base::dbus::Object m_object;
    tilanux::base::dbus::Proxy m_appearance;
    tilanux::base::dbus::Match m_darkModeChanged;
    tilanux::base::dbus::Match m_accentColorChanged;
    tilanux::base::dbus::NameWatch m_appearanceOwner;
    tilanux::base::dbus::PendingCall m_refresh;
    tilanux::base::dbus::PendingCall m_refreshAccent;
    uint32_t m_colorScheme = 2;
    int m_accentColor = 7; // Tilanux Silver, the default accent.
};
