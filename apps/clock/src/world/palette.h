// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/geometry.h"
#include "world/sky.h"

namespace clockapp::world {

// The colours of a city's face and card at its sky, blended continuously
// from night through twilight to day, for the window's dark page.
struct SkyPalette
{
    // The face's dial, top to bottom.
    titanium::ui::Color dialTop;
    titanium::ui::Color dialBottom;
    titanium::ui::Color rim;
    titanium::ui::Color ticks;
    titanium::ui::Color numerals;
    titanium::ui::Color hands;
    titanium::ui::Color handShadow;
    // Over the card's top, fading into the card.
    titanium::ui::Color glow;
    // Stars over the dial, 0 by day.
    double stars = 0;

    static SkyPalette of(const Sky& sky);
};

titanium::ui::Color mix(titanium::ui::Color a, titanium::ui::Color b, double t);

// The second hand, the same in every sky.
inline constexpr titanium::ui::Color kSecondHand = titanium::ui::Color::rgb(0xFF7A1A);

} // namespace clockapp::world
