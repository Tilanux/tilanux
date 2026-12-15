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
    tilanux::ui::Color dialTop;
    tilanux::ui::Color dialBottom;
    tilanux::ui::Color rim;
    tilanux::ui::Color ticks;
    tilanux::ui::Color numerals;
    tilanux::ui::Color hands;
    tilanux::ui::Color handShadow;
    // Over the card's top, fading into the card.
    tilanux::ui::Color glow;
    // Stars over the dial, 0 by day.
    double stars = 0;

    static SkyPalette of(const Sky& sky);
};

tilanux::ui::Color mix(tilanux::ui::Color a, tilanux::ui::Color b, double t);

// The second hand, the same in every sky.
inline constexpr tilanux::ui::Color kSecondHand = tilanux::ui::Color::rgb(0xFF7A1A);

} // namespace clockapp::world
