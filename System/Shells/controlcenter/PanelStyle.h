// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_CONTROLCENTER_PANEL_STYLE_H_
#define TILANUX_SHELL_CONTROLCENTER_PANEL_STYLE_H_

#include <string>
#include <string_view>

#include "ui/Geometry.h"

namespace tilanux::ui {
class Painter;
}

namespace tilanux::shell::panel {

inline constexpr double kPopupMargin = 6;
inline constexpr double kPanelRadius = 13;
inline constexpr double kTileRadius = 10;
inline constexpr double kTileShadowSigma = 1.5;
inline constexpr double kTileShadowOffset = 1;

inline constexpr int kHeadingWeight = 600;
double headingSize();
ui::Color badgeInk(bool active);
bool dark();
ui::Color tileColor();
ui::Color tileInkColor();
ui::Color secondaryTextColor();
ui::Color statusSurfaceColor();
ui::Color textColor(double opacity = 1);

// WCAG relative luminance of sRGB 0-255 channels.
double relativeLuminance(double red, double green, double blue);
bool prefersWhite(double luminance);
bool isDark(ui::Color background);
ui::Color on(ui::Color background, double alpha);
ui::Color shade(ui::Color base, double amount);

ui::RectF parityPlate(const ui::RectF &slot, double glyph, double scale);
void paintTile(ui::Painter &painter, const ui::RectF &rect);

double cubicBezier(double x1, double y1, double x2, double y2, double t);
double glide(double t);

// `white` picks dark/<name>.svg, else light/<name>.svg, under controlcenter/.
std::string artwork(std::string_view name, bool white);
std::string artwork(std::string_view name);

} // namespace tilanux::shell::panel

#endif // TILANUX_SHELL_CONTROLCENTER_PANEL_STYLE_H_
