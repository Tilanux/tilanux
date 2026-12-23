// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "decoration/ThemePreferences.h"
#include "runtime/MainLoop.h"
#include "runtime/Preferences.h"
#include "decoration/DecorationTheme.h"

namespace tilanux::decoration {

ThemePreferences::ThemePreferences(Theme &theme)
    : m_theme(theme)
    , m_preferences(base::dbus::Connection::session(core::mainLoop()), preferencesFile("services"))
    , m_changes(ui::Theme::changed().connect([this] { apply(); }))
{
    apply();
}

void ThemePreferences::apply()
{
    const auto &theme = ui::Theme::current();
    m_theme.setDarkMode(theme.darkMode);
    m_theme.setContinuousCorners(theme.continuousCorners);
    m_theme.setReduceTransparency(theme.reduceTransparency);
    m_theme.setColoredWindowControls(theme.coloredWindowControls);
    m_theme.setAccentColor(theme.accentIndex);
    m_theme.setCaptionPointSize(theme.fontPointSize);
}

} // namespace tilanux::decoration
