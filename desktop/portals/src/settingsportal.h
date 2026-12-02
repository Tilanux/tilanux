#pragma once

#include "base/dbus.h"

#include <cstdint>
#include <string>

class SettingsPortal
{
public:
    // `servicesConfig` is titanium-services' settings file, read once for
    // the dark mode and the accent until the live values arrive.
    SettingsPortal(titanium::base::dbus::Connection *bus, const std::string &servicesConfig);

    bool publish();

    uint32_t version() const { return 1; }

private:
    void readAll(titanium::base::dbus::MethodCall &call) const;
    void read(titanium::base::dbus::MethodCall &call) const;
    void setDarkMode(bool darkMode);
    void setAccentColor(int accentColor);
    // The accent as the settings standard spells it: "srgb(r,g,b)". Titanium
    // Silver lightens in the dark appearance, so it follows the mode.
    std::string accentColorString() const;
    void refreshAppearance();

    titanium::base::dbus::Connection *m_bus;
    titanium::base::dbus::Object m_object;
    titanium::base::dbus::Proxy m_appearance;
    titanium::base::dbus::Match m_darkModeChanged;
    titanium::base::dbus::Match m_accentColorChanged;
    titanium::base::dbus::NameWatch m_appearanceOwner;
    titanium::base::dbus::PendingCall m_refresh;
    titanium::base::dbus::PendingCall m_refreshAccent;
    uint32_t m_colorScheme = 2;
    int m_accentColor = 7; // Titanium Silver, the default accent.
};
