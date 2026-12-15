// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstdint>

#include "ui/ColorProvider.h"

// The text editor's own colours, after the toolkit's; colors.cpp gives them
// for each theme. The code's colours are the syntax theme's.
enum class EditorColor : uint16_t {
    WindowBackground = uint16_t(tilanux::ui::ColorId::ApplicationFirst),
};

void addEditorColors(tilanux::ui::ColorMixer &mixer, const tilanux::ui::Theme &theme);

// Added before main by every program that names one of the colours.
[[maybe_unused]] inline const bool editorColorsAdded = (tilanux::ui::ColorProvider::addMixer(addEditorColors), true);
