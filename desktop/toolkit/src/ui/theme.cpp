// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/theme.h"

#include "ui/application.h"
#include "ui/text_context.h"

namespace titanium::ui {

static Theme s_current = Theme::light();
static uint64_t s_generation = 0;

Theme Theme::light()
{
    // The Titanium Silver light palette: neutral metallic surfaces, graphite
    // ink, and the Silver accent's graphite tone.
    Theme theme;
    theme.darkMode = false;
    theme.background = Color::rgb(0xF3F4F5);
    theme.secondBackground = Color::rgb(0xFFFFFF);
    theme.alternateBackground = Color::rgb(0xE4E6E8);
    theme.text = Color::rgb(0x24262A);
    theme.disabledText = Color::rgb(0x62676F);
    theme.border = Color::rgb(0xD5D8DC);
    theme.highlight = accent::entry(accent::silver).color(false);
    theme.highlightedText = accent::entry(accent::silver).foreground(false);
    return theme;
}

Theme Theme::dark()
{
    // The Titanium Silver dark palette: graphite surfaces, silver ink, and
    // the Silver accent's lightened tone with dark ink on it.
    Theme theme;
    theme.darkMode = true;
    theme.background = Color::rgb(0x191B1E);
    theme.secondBackground = Color::rgb(0x24272B);
    theme.alternateBackground = Color::rgb(0x2D3035);
    theme.text = Color::rgb(0xF0F1F3);
    theme.disabledText = Color::rgb(0xA3A9B2);
    theme.border = Color::rgb(0x393D43);
    theme.highlight = accent::entry(accent::silver).color(true);
    theme.highlightedText = accent::entry(accent::silver).foreground(true);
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

} // namespace titanium::ui
