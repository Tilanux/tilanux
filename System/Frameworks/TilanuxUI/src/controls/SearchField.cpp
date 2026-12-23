// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ColorProvider.h"
#include "ui/SearchField.h"

#include "ui/Icon.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

namespace tilanux::ui {

static constexpr double kGlyphSize = 14;
static constexpr double kFocusRing = 2;

// A press area over the glyph: it takes the press, and the click clears.
class SearchField::ClearButton : public Icon
{
public:
    explicit ClearButton(SearchField* field)
        : Icon("clear", kGlyphSize)
        , m_field(field)
    {
    }

    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const PointerEvent&) override { m_pressed = true; }

    void pointerRelease(const PointerEvent& event) override
    {
        const bool clicked = m_pressed && localRect().contains(event.position);
        m_pressed = false;
        if (clicked)
            m_field->setText({});
    }

private:
    SearchField* m_field;
    bool m_pressed = false;
};

SearchField::SearchField(std::string placeholder, Style style)
    : m_search(addChild<Icon>("search", kGlyphSize))
    , m_clear(addChild<ClearButton>(this))
{
    if (style == Style::Form) {
        setIconMetrics(8, 4, 4);
        setLayoutHints({.fillWidth = true});
    }
    setPlaceholder(std::move(placeholder));
    setFrameVisible(false);
    m_clear->setVisible(false);
    updateMargins();
}

void SearchField::setFill(std::optional<ColorRecipe> fill)
{
    m_fill = std::move(fill);
    requestPaint();
}

void SearchField::setGlyphColor(std::optional<ColorRecipe> color)
{
    m_search->setColor(color);
    m_clear->setColor(color);
}

void SearchField::setIconMetrics(double inset, double gap, double hitMargin)
{
    if (inset == m_inset && gap == m_gap && hitMargin == m_hitMargin)
        return;
    m_inset = inset;
    m_gap = gap;
    m_hitMargin = hitMargin;
    updateMargins();
    requestLayout();
}

void SearchField::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    const RectF bounds = localRect();
    const Color defaultFill = theme.darkMode ? Color::rgb(0xFFFFFF).withAlpha(0.08)
                                             : Color::rgb(0x000000).withAlpha(0.055);
    const Color fill = m_fill ? m_fill->resolve() : defaultFill;
    const bool focused = hasFocus();
    const Color border = focused ? theme.highlight
                                 : (theme.darkMode ? Color::rgb(0xFFFFFF).withAlpha(0.08)
                                                   : Color::rgb(0x000000).withAlpha(0.06));
    // A softly rectangular field, not a pill.
    const double radius = theme.mediumRadius;
    painter.drawRoundedRect(bounds, {radius, 0, Corners::Circular}, fill, 1, border);
    if (focused) {
        painter.drawRoundedRect(bounds.adjusted(-kFocusRing, -kFocusRing, kFocusRing, kFocusRing),
                                {radius, -kFocusRing, Corners::Circular}, Color{0, 0, 0, 0}, 2,
                                color(ColorId::TextFieldFocusRing));
    }
    TextField::paint(painter);
}

void SearchField::layout()
{
    const RectF bounds = localRect();
    const double top = (bounds.height - kGlyphSize) / 2;
    m_search->setGeometry({m_inset, top, kGlyphSize, kGlyphSize});
    m_clear->setGeometry({bounds.width - m_inset - kGlyphSize - m_hitMargin, top - m_hitMargin,
                          kGlyphSize + 2 * m_hitMargin, kGlyphSize + 2 * m_hitMargin});
}

void SearchField::textChanged()
{
    m_clear->setVisible(!text().empty());
    updateMargins();
}

void SearchField::updateMargins()
{
    const double glyphEnd = m_inset + kGlyphSize + m_gap;
    setTextMargins(glyphEnd, text().empty() ? m_inset : glyphEnd);
}

} // namespace tilanux::ui
