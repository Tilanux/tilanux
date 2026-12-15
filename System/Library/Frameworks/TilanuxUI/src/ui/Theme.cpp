// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Theme.h"

#include <cmath>

#include "ui/Application.h"
#include "ui/AppearanceScope.h"
#include "ui/TextContext.h"

namespace tilanux::ui {

static Theme s_session = Theme::light();
static Theme s_current = s_session;
static Theme s_other = Theme::dark();
static std::optional<bool> s_applicationMode;
static thread_local std::optional<bool> s_localMode;
static uint64_t s_generation = 0;

Theme Theme::light()
{
    // Neutral Sequoia light palette: clean canvas, crisp elevated surfaces,
    // high-contrast primary ink, and Blue default accent.
    Theme theme;
    theme.darkMode = false;
    theme.background = Color::rgb(0xF5F5F5);
    theme.secondBackground = Color::rgb(0xFFFFFF);
    theme.alternateBackground = Color::rgb(0xEAEAEA);
    theme.text = Color::rgb(0x1D1D1F);
    theme.disabledText = Color::rgb(0x6E6E73);
    theme.border = Color::rgb(0xD8D8DC);
    theme.highlight = accent::entry(accent::defaultIndex).color(false);
    theme.highlightedText = accent::entry(accent::defaultIndex).foreground(false);
    return theme;
}

Theme Theme::dark()
{
    // Neutral Sequoia dark palette: deep charcoal surfaces, crisp primary ink,
    // and bright Blue default accent.
    Theme theme;
    theme.darkMode = true;
    theme.background = Color::rgb(0x1E1E1E);
    theme.secondBackground = Color::rgb(0x28282A);
    theme.alternateBackground = Color::rgb(0x323235);
    theme.text = Color::rgb(0xF5F5F7);
    theme.disabledText = Color::rgb(0x98989D);
    theme.border = Color::rgb(0x3D3D41);
    theme.highlight = accent::entry(accent::defaultIndex).color(true);
    theme.highlightedText = accent::entry(accent::defaultIndex).foreground(true);
    return theme;
}

Theme AppearancePreferences::resolve() const
{
    Theme result = dark ? Theme::dark() : Theme::light();
    if (accentIndex >= 0 && accentIndex < accent::count)
        result.accentIndex = accentIndex;
    const auto& selected = accent::entry(result.accentIndex);
    result.highlight = selected.color(dark);
    result.highlightedText = selected.foreground(dark);
    if (std::isfinite(points) && points > 0)
        result.fontPointSize = points;
    result.fontFamily = font;
    result.fixedFontFamily = fixedFont;
    if (!icons.empty())
        result.iconTheme = icons;
    result.continuousCorners = continuousCorners;
    result.coloredWindowControls = coloredWindowControls;
    result.reduceTransparency = reduceTransparency;
    return result;
}

Theme Theme::withMode(bool darkModeOverride) const
{
    if (darkModeOverride == darkMode)
        return *this;
    const Theme colors = darkModeOverride ? dark() : light();
    Theme result = *this;
    result.darkMode = darkModeOverride;
    result.background = colors.background;
    result.secondBackground = colors.secondBackground;
    result.alternateBackground = colors.alternateBackground;
    result.text = colors.text;
    result.border = colors.border;
    result.disabledText = colors.disabledText;
    const auto& selected = accent::entry(accentIndex);
    if (highlight == selected.color(darkMode)) {
        result.highlight = selected.color(darkModeOverride);
        result.highlightedText = selected.foreground(darkModeOverride);
    }
    return result;
}

AppearanceScope::AppearanceScope(std::optional<bool> dark)
    : m_previous(std::exchange(s_localMode, dark))
{
}

AppearanceScope::~AppearanceScope()
{
    s_localMode = m_previous;
}

const Theme& Theme::current()
{
    return s_localMode && *s_localMode != s_current.darkMode ? s_other : s_current;
}

const Theme& Theme::applicationTheme()
{
    return s_current;
}

void Theme::setApplicationDarkMode(std::optional<bool> dark)
{
    if (s_applicationMode == dark)
        return;
    s_applicationMode = dark;
    setCurrent(s_session);
}

void Theme::setSessionPreferences(const Theme& theme)
{
    if (theme != s_session)
        setCurrent(theme);
}

// An explicit refresh may also reflect a change of renderer materials.
void Theme::setCurrent(const Theme& preferences)
{
    s_session = preferences;
    const Theme theme = preferences.withMode(s_applicationMode.value_or(preferences.darkMode));
    s_other = theme.withMode(!theme.darkMode);
    const bool fontChanged = theme.fontFamily != s_current.fontFamily
        || theme.fixedFontFamily != s_current.fixedFontFamily;
    s_current = theme;
    if (Application* application = Application::instance(); application && fontChanged)
        application->fontsChanged();
    ++s_generation;
    if (Application* application = Application::instance())
        application->themeChanged();
    changed().emit();
}

uint64_t Theme::generation()
{
    return s_generation;
}

base::Signal<>& Theme::changed()
{
    static base::Signal<> signal;
    return signal;
}

} // namespace tilanux::ui
