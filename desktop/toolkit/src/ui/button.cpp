// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/button.h"

#include <algorithm>
#include <utility>

#include "ui/color_provider.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/theme.h"

namespace tilanux::ui {

static constexpr double kMinimumWidth = 60;
static constexpr double kMinimumHeight = 26;

Button::Button(std::string text)
    : m_label(addChild<Label>(std::move(text)))
{
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    // A button colours its icon and label instead of fading them.
    m_label->setFadesWhenDisabled(false);
}

Button::~Button() = default;

std::string Button::accessibleName() const
{
    auto name = View::accessibleName();
    return name.empty() ? m_label->text() : name;
}

void Button::setText(std::string text)
{
    m_label->setText(std::move(text));
}

SizeF Button::sizeHint() const
{
    const Theme& theme = Theme::current();
    const SizeF text = m_label->sizeHint();
    return {std::max(kMinimumWidth, text.width + 2 * theme.largeSpacing),
            std::max(kMinimumHeight, text.height + 2 * theme.smallSpacing)};
}

void Button::layout()
{
    const Theme& theme = Theme::current();
    const double padding = theme.largeSpacing;
    m_label->setGeometry(localRect().adjusted(padding, 0, -padding, 0));
    m_label->setColor(isEnabled() ? std::nullopt : std::optional<Color>(theme.disabledText));
}

void Button::enabledChanged()
{
    requestLayout();
    requestPaint();
}

void Button::paint(Painter& painter)
{
    const Theme& theme = Theme::current();
    const bool enabled = isEnabled();
    ColorId background = ColorId::ButtonBackground;
    if (enabled && m_pressed)
        background = ColorId::ButtonBackgroundPressed;
    else if (enabled && m_hovered)
        background = ColorId::ButtonBackgroundHovered;
    const RectF bounds = localRect();
    const Color border = hasVisibleFocus()
        ? color(ColorId::ButtonFocusRing)
        : (theme.darkMode ? Color::rgb(0xFFFFFF).withAlpha(0.10) : Color::rgb(0x000000).withAlpha(0.14));
    painter.drawRoundedRect(bounds, {theme.mediumRadius, 0, themeCorners()}, color(background),
                            hasVisibleFocus() ? 2 : 1 / painter.scale(), border);
}

void Button::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void Button::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void Button::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestPaint();
}

void Button::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

bool Button::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier)
        return false;
    if (event.key == key::Space) {
        m_pressed = true;
        requestPaint();
        return true;
    }
    if (event.key == key::Return || event.key == key::KeypadEnter) {
        if (onClicked)
            onClicked();
        return true;
    }
    return false;
}

bool Button::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !m_pressed)
        return false;
    m_pressed = false;
    requestPaint();
    if (onClicked)
        onClicked();
    return true;
}

} // namespace tilanux::ui
