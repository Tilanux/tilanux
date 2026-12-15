// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/popup_glass.h"

#include <algorithm>

#include "ui/theme.h"

namespace tilanux::ui {

GlassMaterial popupGlass(bool darkMode)
{
    return popupGlass(darkMode, SurfaceRole::Menu);
}

GlassMaterial popupGlass(bool darkMode, SurfaceRole role)
{
    GlassMaterial glass;
    glass.blurSigma = 12;
    glass.bevel = 0;
    glass.depth = 0;
    glass.ior = 1;
    glass.profile = 1;
    glass.displacement = 0;
    glass.chroma = 0;
    glass.saturation = 1.25;
    if (darkMode) {
        glass.tintRed = 0.15;
        glass.tintGreen = 0.15;
        glass.tintBlue = 0.17;
        glass.tintAlpha = 0.78;
    } else {
        glass.tintRed = 0.97;
        glass.tintGreen = 0.97;
        glass.tintBlue = 0.98;
        glass.tintAlpha = 0.76;
    }
    switch (role) {
    case SurfaceRole::MenuBar:
        glass.tintRed = glass.tintGreen = darkMode ? 0.12 : 0.96;
        glass.tintBlue = darkMode ? 0.14 : 0.98;
        glass.tintAlpha = darkMode ? 0.42 : 0.48;
        break;
    case SurfaceRole::Sidebar:
        glass.tintAlpha = darkMode ? 0.77 : 0.72;
        glass.saturation = 1.1;
        break;
    case SurfaceRole::Menu:
        break;
    case SurfaceRole::Status:
        glass.tintAlpha = darkMode ? 0.73 : 0.68;
        break;
    case SurfaceRole::Notification:
        glass.tintAlpha = darkMode ? 0.80 : 0.74;
        glass.saturation = 1.14;
        break;
    case SurfaceRole::ControlCenter:
        glass.tintAlpha = darkMode ? 0.66 : 0.59;
        break;
    case SurfaceRole::Dialog:
        glass.tintAlpha = darkMode ? 0.86 : 0.88;
        break;
    case SurfaceRole::Utility:
        glass.tintAlpha = 0.74;
        glass.saturation = 1.12;
        break;
    }
    return glass;
}

void applySidebarMaterial(Window& window, double width)
{
    if (width <= 0 || !window.backgroundGlassAvailable()) {
        window.setBackgroundBlur({}, 0);
        window.setBackgroundGlass(std::nullopt);
        window.setBackgroundColor(ColorId::Background);
        return;
    }
    const auto& theme = Theme::current();
    auto glass = popupGlass(theme.darkMode, SurfaceRole::Sidebar);
    if (!window.isActive())
        glass.tintAlpha = 0.90;
    PopupGlass::prepare(window);
    window.setBackgroundGlass(glass);
    // Extend the two right corners under the opaque content pane.
    const auto size = window.size();
    const double radius = theme.windowRadius;
    window.setBackgroundBlur({0, 0, std::min(size.width, width + radius), size.height}, radius);
}

bool PopupGlass::update(Window& window)
{
    if (!window.backgroundGlassAvailable())
        return false;
    const bool darkMode = Theme::current().darkMode;
    if (m_darkMode != darkMode) {
        m_darkMode = darkMode;
        window.setBackgroundGlass(popupGlass(darkMode));
    }
    return true;
}

void PopupGlass::prepare(Window& window)
{
    window.setBackgroundColor(Color::rgb(0x000000).withAlpha(0));
    window.setTranslucentSubpixelText(!window.backgroundGlassAvailable());
}

} // namespace tilanux::ui
