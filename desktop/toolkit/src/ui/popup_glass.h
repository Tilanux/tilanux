// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <optional>

#include "ui/window.h"

namespace tilanux::ui {

enum class SurfaceRole { MenuBar, Menu, Status, Notification, ControlCenter, Dialog, Utility, Sidebar };

GlassMaterial popupGlass(bool darkMode);
GlassMaterial popupGlass(bool darkMode, SurfaceRole role);
void applySidebarMaterial(Window& window, double width);

// A popup's glass, kept in the theme's colours.
class PopupGlass
{
public:
    // Asks the window for the glass when the theme changed since; true when
    // the compositor draws it, and then the popup paints no fill of its own.
    bool update(Window& window);
    // A popup window's transparent background, before its first paint. Over
    // the glass the text sits on transparent pixels, where one alpha per
    // pixel cannot carry per-channel coverage, so it is greyscale there.
    static void prepare(Window& window);

private:
    std::optional<bool> m_darkMode;
};

} // namespace tilanux::ui
