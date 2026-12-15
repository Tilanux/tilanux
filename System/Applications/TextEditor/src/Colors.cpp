// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Colors.h"
#include "SyntaxTheme.h"

#include "ui/Theme.h"

using namespace tilanux::ui;

void addEditorColors(ColorMixer &mixer, const Theme &theme)
{
    const bool dark = theme.darkMode;

    mixer[EditorColor::WindowBackground] = SyntaxTheme::windowBackground(dark);
}
