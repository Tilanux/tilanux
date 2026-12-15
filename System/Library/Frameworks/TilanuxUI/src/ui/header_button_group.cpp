// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/header_button_group.h"

#include "ui/header_button.h"

namespace tilanux::ui {

HeaderButtonGroup::HeaderButtonGroup()
{
    setMovesWindow(true);
}

HeaderButton* HeaderButtonGroup::addButton(std::string glyph, double glyphSize)
{
    auto* button = addChild<HeaderButton>(std::string(), kSegment);
    button->setGlyph(std::move(glyph), glyphSize);
    button->setSegment(true);
    m_buttons.push_back(button);
    return button;
}

SizeF HeaderButtonGroup::sizeHint() const
{
    int visible = 0;
    for (const HeaderButton* button : m_buttons) {
        if (button->isVisible())
            ++visible;
    }
    return {visible * kSegment, kSegment};
}

void HeaderButtonGroup::layout()
{
    const RectF bounds = localRect();
    const SizeF hint = sizeHint();
    const double width = hint.width > 0 ? bounds.width * kSegment / hint.width : 0;
    double x = 0;
    for (HeaderButton* button : m_buttons) {
        if (!button->isVisible())
            continue;
        button->setGeometry({x, 0, width, bounds.height});
        x += width;
    }
}

} // namespace tilanux::ui
