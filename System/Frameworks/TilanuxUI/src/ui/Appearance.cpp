// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Appearance.h"

#include "base/Settings.h"

namespace tilanux::ui {

static void applyAppearance(const AppearancePreferences& appearance)
{
    const Theme theme = appearance.resolve();
    Theme::setSessionPreferences(theme);
}

AppearanceSubscription::AppearanceSubscription(base::dbus::Connection* bus, const std::string& settingsPath)
    : m_settingsPath(settingsPath)
    , m_service(bus, "org.tilanux.Services", "/org/tilanux/Services/Appearance",
                "org.tilanux.Services.Appearance")
{
    loadPreferences();
    if (!bus)
        return;
    m_changes = m_service.onSignal("", [this](const base::dbus::Message& message) {
        const auto member = message.member();
        if (member == "darkModeChanged" || member == "systemFontChanged"
            || member == "systemFontPointSizeChanged" || member == "iconThemeChanged"
            || member == "continuousCornersChanged" || member == "reduceTransparencyChanged"
            || member == "coloredWindowControlsChanged" || member == "accentColorChanged")
            refresh();
    });
    m_owner = bus->watchName("org.tilanux.Services", [this](const std::string& owner) {
        m_read = {};
        if (owner.empty())
            loadPreferences();
        else
            refresh();
    });
}

void AppearanceSubscription::loadPreferences()
{
    const base::Settings settings(m_settingsPath);
    applyAppearance({settings.boolValue("Appearance/DarkMode", false),
                     int(settings.intValue("Appearance/AccentColor", accent::defaultIndex)),
                     settings.doubleValue("Appearance/FontSize", 9.75),
                     settings.stringValue("Appearance/Font", "Inter"),
                     settings.stringValue("Appearance/FixedFont", "Noto Mono"),
                     settings.stringValue("Appearance/IconTheme", ""),
                     settings.boolValue("Appearance/ContinuousCorners", true),
                     settings.boolValue("Appearance/ColoredWindowControls", true),
                     settings.boolValue("Appearance/ReduceTransparency", false)});
}

void AppearanceSubscription::refresh()
{
    m_read = m_service.getAllAsync([this](const base::dbus::Reply& reply) {
        auto completed = std::move(m_read);
        const auto values = reply.value<base::dbus::VariantMap>();
        if (!values) {
            loadPreferences();
            return;
        }
        const auto read = [&]<class T>(const char* key, T& target) {
            const auto it = values->find(key);
            if (it != values->end())
                target = it->second.get<T>().value_or(target);
        };
        AppearancePreferences settings;
        read("isDarkMode", settings.dark);
        read("accentColor", settings.accentIndex);
        read("systemFontPointSize", settings.points);
        read("systemFont", settings.font);
        read("systemFixedFont", settings.fixedFont);
        read("iconTheme", settings.icons);
        read("continuousCorners", settings.continuousCorners);
        read("coloredWindowControls", settings.coloredWindowControls);
        read("reduceTransparency", settings.reduceTransparency);
        applyAppearance(settings);
    });
}

} // namespace tilanux::ui
