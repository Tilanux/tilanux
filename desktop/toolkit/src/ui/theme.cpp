// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/theme.h"

#include "ui/application.h"
#include "ui/text_context.h"

namespace tilanux::ui {

static Theme s_current = Theme::light();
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

const Theme& Theme::current()
{
    return s_current;
}

void Theme::setCurrent(const Theme& theme)
{
    const bool fontChanged = theme.fontFamily != s_current.fontFamily;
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
