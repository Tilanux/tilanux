// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Button.h"

#include <algorithm>
#include <utility>

#include "ui/ColorProvider.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

namespace tilanux::ui {

static constexpr double kMinimumWidth = 60;
static constexpr double kMinimumHeight = 26;

Button::Button(std::string text, Style style)
    : m_label(addChild<Label>(std::move(text)))
    , m_style(style)
{
    if (style == Style::Form)
        setLayoutHints({.fillWidth = true});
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
    if (m_style == Style::Form)
        return {text.width + 4 * theme.mediumSpacing, std::max(28.0, text.height + 2 * theme.smallSpacing)};
    if (m_style == Style::Inline || m_style == Style::Tinted)
        return {std::max(64.0, text.width + 2 * theme.largeSpacing),
                std::max(32.0, text.height + 2 * theme.smallSpacing)};
    return {std::max(kMinimumWidth, text.width + 2 * theme.largeSpacing),
            std::max(kMinimumHeight, text.height + 2 * theme.smallSpacing)};
}

void Button::layout()
{
    const Theme& theme = Theme::current();
    const double padding = m_style == Style::Form ? 2 * theme.mediumSpacing : theme.largeSpacing;
    m_label->setGeometry(localRect().adjusted(padding, 0, -padding, 0));
    if (!isEnabled())
        m_label->setColor(theme.disabledText);
    else
        m_label->setColor(m_style == Style::Tinted ? std::optional<Color>(theme.highlight) : std::nullopt);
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
    if (m_style == Style::Form) {
        const auto base = color(ColorId::FormButtonBackground);
        const auto fill = enabled && m_pressed ? (theme.darkMode ? base.lighter(1.1) : base.darker(1.2)) : base;
        painter.drawRoundedRect(localRect(), {theme.mediumRadius, 0, themeCorners()}, fill,
                                hasVisibleFocus() ? 2 : 0, color(ColorId::ButtonFocusRing));
        return;
    }
    ColorId background = ColorId::ButtonBackground;
    if (enabled && m_pressed)
        background = ColorId::ButtonBackgroundPressed;
    else if (enabled && m_hovered)
        background = ColorId::ButtonBackgroundHovered;
    if (m_style == Style::Inline || m_style == Style::Tinted) {
        const auto fill = m_style == Style::Tinted && enabled
            ? theme.highlight.withAlpha(m_pressed ? 0.25 : m_hovered ? 0.2 : 0.1) : color(background);
        painter.drawRoundedRect(localRect(), {theme.mediumRadius, 0, themeCorners()}, fill, 1 / painter.scale(),
                                hasVisibleFocus() ? color(ColorId::ButtonFocusRing) : Color{0, 0, 0, 0});
        return;
    }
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
    if (isEnabled() && localRect().contains(event.position) && onClicked) {
        setFocus(FocusReason::Mouse);
        onClicked();
    }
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
