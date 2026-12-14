// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

#include "ui/view.h"

namespace tilanux::ui {

class HeaderButton;

// Toolbar buttons side by side, one square each, with no plate of their own
// at rest: a button shows its plate only while hovered, pressed or checked.
// Hidden buttons give up their square.
class HeaderButtonGroup : public View
{
public:
    static constexpr double kSegment = 26;

    HeaderButtonGroup();

    // One of the toolkit's glyphs, such as "search" or "sidebar".
    HeaderButton* addButton(std::string glyph, double glyphSize = 16);
    const std::vector<HeaderButton*>& buttons() const { return m_buttons; }

    SizeF sizeHint() const override;

protected:
    void layout() override;

private:
    std::vector<HeaderButton*> m_buttons;
};

} // namespace tilanux::ui
