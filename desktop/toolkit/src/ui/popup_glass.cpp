// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/popup_glass.h"

#include "ui/theme.h"

namespace tilanux::ui {

GlassMaterial popupGlass(bool darkMode)
{
    GlassMaterial glass;
    // Sequoia frosted translucent surface: controlled Gaussian blur without
    // refractive lens displacement or chromatic aberration.
    glass.blurSigma = 12;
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
    return glass;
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
