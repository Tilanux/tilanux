// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>
#include <iterator>
#include <optional>
#include <string>

#include "base/Signal.h"
#include "ui/Geometry.h"

namespace tilanux::ui {

// The desktop's colours and metrics. Lengths are logical pixels; font sizes are
// kept in points, as the appearance settings store them.
struct Theme
{
    bool darkMode = false;
    bool reduceTransparency = false;
    int accentIndex = 0;
    bool operator==(const Theme&) const = default;

    Color background;
    Color secondBackground;
    Color alternateBackground;
    Color text;
    Color disabledText;
    Color highlight;
    Color highlightedText;
    // The theme's borders and separators, already tuned for the mode.
    Color border;

    // The geometry of softly rectangular controls: small controls, buttons
    // and text fields, cards and selection panels, menus and popovers, and
    // windows and major panels. Intentionally circular elements (switch
    // handles, sliders, avatars, radio controls, accent swatches) never use
    // these.
    double smallRadius = 4;
    double mediumRadius = 6;
    double menuRadius = 6;
    double bigRadius = 10;
    double hugeRadius = 12;
    double windowRadius = 12;

    double smallSpacing = 6;
    double mediumSpacing = 8;
    double largeSpacing = 12;

    // Empty: fontconfig's sans-serif.
    std::string fontFamily;
    // The appearance's fixed-pitch family; empty for the platform's default.
    std::string fixedFontFamily;
    double fontPointSize = 9.75;
    std::string iconTheme = "Tilanux";
    // The compositor's window corners on large panels.
    bool continuousCorners = true;
    // The title bar controls as red, yellow and green dots instead of plates.
    bool coloredWindowControls = true;

    // Points to logical pixels at the 96 dpi logical resolution.
    double fontSize() const { return fontPointSize * 4 / 3; }
    double smallFontSize() const { return (fontPointSize - 2) * 4 / 3; }

    static Theme light();
    static Theme dark();

    static const Theme& current();
    static const Theme& applicationTheme();
    static void setApplicationDarkMode(std::optional<bool> dark);
    Theme withMode(bool dark) const;
    // Every window lays out and paints again.
    static void setCurrent(const Theme& theme);
    static void setSessionPreferences(const Theme& theme);
    // Counts the changes, for caches of what the theme decides.
    static uint64_t generation();
    // After setCurrent has reached the windows: for what takes the theme
    // outside them.
    static base::Signal<>& changed();
};

namespace accent {

inline constexpr Color blue = Color::rgb(0x0F7AF8);
inline constexpr Color blueDark = Color::rgb(0x1C88FF);
inline constexpr Color red = Color::rgb(0xFF3B30);
inline constexpr Color redDark = Color::rgb(0xFF453A);
inline constexpr Color green = Color::rgb(0x28CD41);
inline constexpr Color greenDark = Color::rgb(0x30D158);
inline constexpr Color purple = Color::rgb(0xAF52DE);
inline constexpr Color purpleDark = Color::rgb(0xBF5AF2);
inline constexpr Color pink = Color::rgb(0xFF2D55);
inline constexpr Color pinkDark = Color::rgb(0xFF375F);
inline constexpr Color orange = Color::rgb(0xFF9500);
inline constexpr Color orangeDark = Color::rgb(0xFF9F0A);
inline constexpr Color grey = Color::rgb(0x8E8E93);
inline constexpr Color greyDark = Color::rgb(0x98989D);
// Tilanux Silver: graphite in the light appearance, silver in the dark.
inline constexpr Color silverLight = Color::rgb(0x50565E);
inline constexpr Color silverDark = Color::rgb(0xB8BEC7);

// One choice of the appearance settings' accent: its colour in the light and
// dark appearances, and the ink that stays readable on each. The classic
// accents keep their colour and white ink in both appearances; Tilanux
// Silver lightens in the dark appearance and takes dark ink on it.
struct Entry
{
    Color light;
    Color dark;
    Color foregroundLight;
    Color foregroundDark;

    constexpr Color color(bool darkMode) const { return darkMode ? dark : light; }
    constexpr Color foreground(bool darkMode) const
    {
        return darkMode ? foregroundDark : foregroundLight;
    }
};

// The accents, in the order of the setting's index. Every existing index
// keeps its meaning and its stored value; Tilanux Silver is appended after
// them so no user's saved accent changes sense.
inline constexpr Entry entries[] = {
    Entry{blue, blueDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{red, redDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{green, greenDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{purple, purpleDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{pink, pinkDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{orange, orangeDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{grey, greyDark, Color::rgb(0xFFFFFF), Color::rgb(0xFFFFFF)},
    Entry{silverLight, silverDark, Color::rgb(0xFFFFFF), Color::rgb(0x202328)},
};

// Default accent for fresh installations, new user accounts, live sessions and
// any unconfigured or invalid setting: Sequoia Blue (index 0).
inline constexpr int defaultIndex = 0;
// Preserved index of the legacy Silver accent.
inline constexpr int silver = 7;
inline constexpr int count = int(std::size(entries));

// The entry of an accent index. Anything out of range resolves to the
// default, so a corrupt or future setting still produces a readable theme.
inline constexpr const Entry& entry(int index)
{
    return (index >= 0 && index < count) ? entries[index] : entries[defaultIndex];
}

} // namespace accent

struct AppearancePreferences
{
    bool dark = false;
    int accentIndex = accent::defaultIndex;
    double points = 9.75;
    std::string font;
    std::string fixedFont;
    std::string icons;
    bool continuousCorners = true;
    bool coloredWindowControls = true;
    bool reduceTransparency = false;

    Theme resolve() const;
};

} // namespace tilanux::ui
