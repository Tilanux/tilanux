// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_EMBEDDED_COMPOSITOR_COLORS_H_
#define TILANUX_EMBEDDED_COMPOSITOR_COLORS_H_

#include <cstdint>

#include "ui/ColorProvider.h"

namespace tilanux::embedded {

enum class CompositorColor : uint16_t {
    SwitcherName = uint16_t(ui::ColorId::ApplicationFirst),

    DockDivider,

    LevelTrackBackground,
    LevelTrackOutline,
    LevelTrackFill,
    LevelTrackKnob,
    LevelTrackKnobShadow,
    LevelTrackSunkenBackground,
    LevelTrackSunkenOutline,
    LevelTrackSunkenKnobOutline,
    LevelTrackSunkenKnobShadow,

    ClipboardSurface,
    ClipboardHairline,

    NotificationSecondaryText,
    NotificationCentreCard,
    NotificationCentreEmptyText,
};

void addCompositorColors(ui::ColorMixer &mixer, const ui::Theme &theme);

// Added before main by every program that names one of the colours.
[[maybe_unused]] inline const bool compositorColorsAdded = (ui::ColorProvider::addMixer(addCompositorColors), true);

} // namespace tilanux::embedded

#endif // TILANUX_EMBEDDED_COMPOSITOR_COLORS_H_
