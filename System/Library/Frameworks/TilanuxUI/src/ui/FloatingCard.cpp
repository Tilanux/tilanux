// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/FloatingCard.h"

#include <algorithm>
#include <cmath>
#include "ui/ColorProvider.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

namespace tilanux::ui {

std::string CardButton::accessibleName() const
{
    const auto name = View::accessibleName();
    return name.empty() && m_label ? m_label->text() : name;
}

CardButton::CardButton(double size, Style style)
    : m_size(size)
    , m_style(style)
{
}

void CardButton::setGlyph(std::string name, double iconSize)
{
    if (!m_icon)
        m_icon = addChild<Icon>(std::move(name), iconSize);
    else
        m_icon->setIconName(std::move(name));
    m_icon->setSize(iconSize);
    m_iconSize = iconSize;
    requestLayout();
}

Label *CardButton::setLabel(std::string text, double padding)
{
    if (!m_label)
        m_label = addChild<Label>();
    m_label->setText(std::move(text));
    m_padding = padding;
    requestLayout();
    return m_label;
}

void CardButton::setChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    if (m_label)
        m_label->setColor(checked ? ColorId::Highlight : ColorId::Text);
    requestPaint();
}

double CardButton::iconSize() const
{
    return m_iconSize > 0 ? m_iconSize : std::round(m_size);
}

SizeF CardButton::sizeHint() const
{
    if (m_label)
        return {std::ceil(m_label->sizeHint().width) + 2 * m_padding, m_size};
    return {m_size, m_size};
}

void CardButton::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    const double icon = iconSize();
    const double x = std::round((width - icon) / 2);
    const double y = std::round((height - icon) / 2);
    if (m_icon) {
        m_icon->setGeometry({x, y, icon, icon});
        m_icon->setColor(ColorId::Text);
        m_icon->setOpacity(isEnabled() ? 1 : 0.35);
    }
    if (m_label) {
        const SizeF size = m_label->sizeHint();
        m_label->setGeometry({std::round(width / 2) - std::round(size.width / 2), std::round(height / 2) - std::round(size.height / 2),
                              size.width, size.height});
    }
}

void CardButton::paint(Painter &painter)
{
    ActionButton::paint(painter);
    if (m_style == Style::Pill) {
        const double alpha = isPressed() ? 0.12 : isHovered() ? 0.08 : 0.05;
        const auto ink = Theme::current().text;
        painter.fillRoundedRect(localRect(), geometry().height / 2, ink.withAlpha(alpha * ink.a / 255.0));
        return;
    }
    Color fill = m_checked ? Theme::current().highlight.withAlpha(0.18) : Color{0, 0, 0, 0};
    if (isEnabled()) {
        if (isPressed())
            fill = color(ColorId::RoundButtonPressed);
        else if (isHovered())
            fill = color(ColorId::RoundButtonHovered);
    } else {
        fill = {0, 0, 0, 0};
    }
    if (fill.a == 0)
        return;
    // Whole device pixels of the icon's parity, so the snapped plate and the
    // snapped icon share a centre wherever the button lands.
    const double ratio = painter.scale();
    const double icon = iconSize();
    const auto plateLength = [&](double length) {
        double pixels = std::round(length * ratio);
        if (int64_t(pixels - std::round(icon * ratio)) % 2 != 0)
            pixels -= 1;
        return pixels / ratio;
    };
    const double margin = std::round(m_size * 0.1);
    const double width = plateLength(geometry().width - margin * 2);
    const double height = plateLength(geometry().height - margin * 2);
    const double iconX = std::round((geometry().width - icon) / 2);
    const double iconY = std::round((geometry().height - icon) / 2);
    const RectF plate{iconX + (icon - width) / 2, iconY + (icon - height) / 2, width, height};
    painter.drawRoundedRect(plate, {std::min(width, height) / 2, 0, Corners::Circular}, fill);
}

bool CardField::keyPress(const KeyEvent& event)
{
    if ((event.key == key::Return || event.key == key::KeypadEnter) && onReturn) {
        onReturn(event.modifiers & ShiftModifier);
        return true;
    }
    if (event.key == key::Escape && onEscape) {
        onEscape();
        return true;
    }
    return TextField::keyPress(event);
}

// A shadow radius of 16 is a Gaussian of deviation (16 + 1) / 3.3333.
static constexpr double kShadowSigma = 17 / 3.3333;

FloatingCard::FloatingCard()
{
    setVisible(false);
}

RectF FloatingCard::visualRect() const
{
    const double reach = Painter::shadowReach(kShadowSigma);
    return localRect().adjusted(-reach, -reach + 3, reach, reach + 3);
}

void FloatingCard::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    // Concentric with the field inside; too small a card for continuous corners.
    const double radius = theme.smallRadius + padding;
    const RectF plate = localRect();
    painter.drawShadow(plate, radius, kShadowSigma, Color {0, 0, 0, 255}.withAlpha(theme.darkMode ? 0.35 : 0.16),
                       {0, 3});
    painter.drawRoundedRect(plate, {radius, 0, Corners::Circular}, theme.secondBackground, 1 / painter.scale(),
                            theme.text.withAlpha(theme.darkMode ? 0.12 : 0.08));
}

} // namespace tilanux::ui
