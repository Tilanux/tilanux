// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>

#include "ui/bitmap.h"
#include "ui/geometry.h"

namespace tilanux::ui {

class Painter;

// The close, minimize and maximize controls at a window's start, for the
// toolkit's headers and for frames drawn outside a toolkit window.
namespace window_controls {

inline constexpr double kButton = 20;
inline constexpr double kSpacing = 6;
inline constexpr double kColoredSpacing = 0;
// Room around a control's square for a plate's shadow.
inline constexpr double kShadowMargin = 5;
// A dialog's lone close control sits as far from the top as from the start,
// in a title bar that leaves the same room under it; the title shares its line.
inline constexpr double kDialogCloseInset = 9;
inline constexpr double kDialogHeaderHeight = 2 * kDialogCloseInset + kButton;

struct State
{
    // "close", "minimize", "maximize" or "restore"; "dialog-close" is a
    // dialog's only control. Each is a light plate always showing its glyph.
    std::string artwork;
    // A small dot instead, red, yellow or green while the window is active
    // or the pointer is on the row, its glyph only under the pointer; never
    // for "dialog-close".
    bool colored = false;
    // The header's mode.
    bool dark = false;
    bool active = false;
    bool enabled = true;
    // The pointer over the control, or, when colored, over the row it sits in.
    bool hovered = false;
    bool pressed = false;
};

void paint(Painter& painter, const RectF& bounds, const State& state);
// What paint may cover for a control in `bounds`: a plate's shadow reaches
// past them.
RectF visualRect(const RectF& bounds, const State& state);

// The plates' glyph colour; `strong` while the window is active or the
// pointer is on the control.
Color inkColor(bool dark, bool strong);
// A toolbar control's flat plate: a rounded rectangle of whole device
// pixels with no edge light or shadow. `resting` gives it the faint fill of a
// bordered toolbar button; `overlay` adds the hover or press tint. Hover,
// press and resting fills share this one shape, so none can leak past
// another's corners.
inline constexpr double kToolbarPlateRadius = 6;
void paintToolbarPlate(Painter& painter, const RectF& bounds, bool dark, bool resting, double overlay);

// A control `kButton` logical pixels square, `scale` device pixels to one,
// rendered on its own with `kShadowMargin` all round, into a bitmap of
// round((kButton + 2 * kShadowMargin) * scale) pixels.
Bitmap render(const State& state, double scale, Bitmap::Format format = Bitmap::Format::Argb32Premultiplied);

} // namespace window_controls

} // namespace tilanux::ui
