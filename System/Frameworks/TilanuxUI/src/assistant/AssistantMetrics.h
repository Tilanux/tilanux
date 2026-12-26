// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/Geometry.h"

// The metrics the centred assistants (the installer and the Setup Assistant)
// share. The geometry is frozen: these are the values the pages were drawn
// for, kept so both assistants look alike.
namespace tilanux::ui::assistant {

// The width of every page's text and content.
inline constexpr double kContentWidth = 480;
// The window on a typical display, and while the output is unknown: the
// size the pages were laid out for. Its height is its width over root two.
inline constexpr double kWindowWidth = 820;
inline constexpr double kWindowHeight = 580;
// From the window's edges to its buttons and to a page's icon.
inline constexpr double kWindowMargin = 32;
// The window's buttons, kWindowMargin from its bottom.
inline constexpr double kButtonHeight = 36;
// The icon above a page's title.
inline constexpr double kIconSize = 64;
// The radius of the cards, and the gap a row's background keeps to them.
inline constexpr double kCardRadius = 12;
inline constexpr double kCardInset = 4;
// From a card's edges to the text and pictures on it.
inline constexpr double kCardPadding = 20;

// The window takes about this share of the output's logical width, never
// narrower than kWindowWidth, so a typical display keeps the size above, and
// never wider than kMaximumWindowWidth, so an ultrawide display keeps it
// compact.
inline constexpr double kWindowWidthFraction = 0.38;
inline constexpr double kMaximumWindowWidth = 1100;

} // namespace tilanux::ui::assistant

namespace tilanux::ui {

// The assistant window's logical size for an output of the given logical
// width: assistant::kWindowWidthFraction of it in whole logical pixels,
// clamped to [assistant::kWindowWidth, assistant::kMaximumWindowWidth], its
// height the width over root two. An output narrower than the floor gets a
// window as wide as the output, never wider. An unknown output (not finite,
// or under one logical pixel) gets the typical size. Both assistants size
// their window from this one metric.
SizeF assistantWindowSize(double outputLogicalWidth);

} // namespace tilanux::ui
