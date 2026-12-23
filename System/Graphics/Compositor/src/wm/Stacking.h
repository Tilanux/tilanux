// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_WM_STACKING_H_
#define TILANUX_WM_STACKING_H_

#include "wm/Types.h"

namespace tilanux::wm {

class Window;

// No raise or activation may move a window out of the layer its role puts it in.
enum class StackingLayer {
    Desktop = 0,
    Normal = 1,
    // Utility stack windows: above the ordinary windows they sit over, below
    // every always-on-top and system window.
    UtilityStack = 2,
    AlwaysOnTop = 3,
    DesktopPopup = 4,
    Panel = 5,
    Launchpad = 6,
    Dock = 7,
    AboveDock = 8,
    Notification = 9,
    Osd = 10,
    Picker = 11,
    Capture = 12,
};

// A panel whose behavior is WindowsCanCover drops into the normal layer.
StackingLayer layerFor(WindowRole role, PanelBehavior behavior);
StackingLayer layerFor(const Window *window);

} // namespace tilanux::wm

#endif // TILANUX_WM_STACKING_H_
