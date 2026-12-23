// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ColorProvider.h"
#include "ui/HeaderButton.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "include/core/SkImage.h"

#include "ui/IconLoader.h"
#include "ui/Label.h"
#include "ui/Keys.h"
#include "ui/HeaderButtonGroup.h"
#include "ui/Painter.h"
#include "ui/Theme.h"
#include "ui/Window.h"
#include "ui/WindowControls.h"

namespace tilanux::ui {

HeaderTextButton::HeaderTextButton(std::string text, bool prominent)
    : m_label(addChild<Label>(std::move(text)))
    , m_prominent(prominent)
{
    m_label->setFontSize(9.5 * 4 / 3);
    m_label->setWeight(prominent ? 600 : 500);
    m_label->setElide(Label::Elide::Right);
    m_label->setFadesWhenDisabled(false);
    m_label->setTextAlignment(Label::TextAlignment::Center);
}

void HeaderTextButton::setText(std::string text)
{
    m_label->setText(std::move(text));
    requestLayout();
}

void HeaderTextButton::setMaximumWidth(double width)
{
    m_maximumWidth = width;
    requestLayout();
}

std::string HeaderTextButton::accessibleName() const
{
    auto name = View::accessibleName();
    return name.empty() ? m_label->text() : name;
}

SizeF HeaderTextButton::sizeHint() const
{
    const auto hint = m_label->sizeHint();
    const double width = std::ceil(hint.width) + 24;
    return {m_maximumWidth > 0 ? std::min(width, m_maximumWidth) : width,
            std::max(HeaderButtonGroup::kSegment, std::ceil(hint.height))};
}

RectF HeaderTextButton::visualRect() const
{
    return window_controls::visualRect(localRect(), {});
}

void HeaderTextButton::layout()
{
    const double scale = window() ? window()->scale() : 1;
    const double baseline = std::round((geometry().height + m_label->capHeight()) * scale / 2) / scale;
    m_label->setGeometry({12, baseline - m_label->baselineOffset(), std::max(0.0, geometry().width - 24),
                          m_label->sizeHint().height});
}

void HeaderTextButton::paint(Painter& painter)
{
    const auto& theme = Theme::current();
    const bool dark = window() ? window()->headerDarkMode() : theme.darkMode;
    const bool active = (window() && window()->isActive()) || isHovered();
    const double overlay = !isEnabled() ? 0 : isPressed() ? 0.08 : isHovered() ? 0.04 : 0;
    window_controls::paintToolbarPlate(painter, localRect(), dark, true, overlay);
    auto ink = m_prominent ? theme.highlight.withAlpha(active ? 1 : 0.5) : window_controls::inkColor(dark, active);
    if (!isEnabled())
        ink = theme.disabledText;
    else if (isPressed())
        ink = ink.withAlpha(0.6 * ink.a / 255.0);
    m_label->setColor(ink);
    ActionButton::paint(painter);
}

// The artwork is drawn on a 24-pixel grid; any other size would be soft.
static constexpr double kArtwork = 24;

HeaderButton::HeaderButton(std::string artwork, double size)
    : m_artwork(std::move(artwork))
    , m_size(size)
{
    setMovesWindow(true);
}

void HeaderButton::setArtwork(std::string artwork)
{
    m_artwork = std::move(artwork);
    requestPaint();
}

void HeaderButton::setGlyph(std::string name, double size)
{
    m_glyph = std::move(name);
    m_glyphSize = size;
    requestPaint();
}

void HeaderButton::setChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    requestPaint();
}

void HeaderButton::setHighlighted(bool highlighted)
{
    if (m_highlighted == highlighted)
        return;
    m_highlighted = highlighted;
    requestPaint();
}

void HeaderButton::setPlateAlphas(PlateAlphas light, PlateAlphas dark)
{
    m_light = light;
    m_dark = dark;
    requestPaint();
}

void HeaderButton::setGlyphColor(std::optional<Color> color)
{
    if (color == m_glyphColor)
        return;
    m_glyphColor = color;
    requestPaint();
}

void HeaderButton::setWindowControl(bool windowControl)
{
    if (m_windowControl == windowControl)
        return;
    m_windowControl = windowControl;
    requestPaint();
}

void HeaderButton::setGroupHovered(bool hovered)
{
    if (m_groupHovered == hovered)
        return;
    m_groupHovered = hovered;
    requestPaint();
}

void HeaderButton::setSegment(bool segment)
{
    if (m_segment == segment)
        return;
    m_segment = segment;
    requestPaint();
}

RectF HeaderButton::visualRect() const
{
    if (!m_windowControl)
        return View::visualRect();
    window_controls::State state;
    state.artwork = currentArtwork();
    state.colored = Theme::current().coloredWindowControls;
    return window_controls::visualRect(localRect(), state);
}

void HeaderButton::paintWindowControl(Painter& painter)
{
    const Window* window = this->window();
    window_controls::State state;
    state.artwork = currentArtwork();
    state.dark = window ? window->headerDarkMode() : Theme::current().darkMode;
    state.active = window && window->isActive();
    state.enabled = isEnabled();
    state.colored = Theme::current().coloredWindowControls;
    state.hovered = m_hovered || (state.colored && m_groupHovered);
    state.pressed = m_pressed || m_checked;
    window_controls::paint(painter, localRect(), state);
}

void HeaderButton::paintSegment(Painter& painter)
{
    const Window* window = this->window();
    const bool dark = window ? window->headerDarkMode() : Theme::current().darkMode;
    const bool pressed = m_pressed || m_checked;
    if (isEnabled() && (pressed || m_hovered || m_highlighted)) {
        // The segment's own square, a pixel in from its neighbours, so two
        // lit segments side by side stay apart.
        const double overlay = dark ? (pressed ? 0.15 : 0.09) : (pressed ? 0.1 : 0.055);
        window_controls::paintToolbarPlate(painter, localRect().adjusted(1, 1, -1, -1), dark, false, overlay);
    }
    if (m_glyph.empty())
        return;
    const RectF bounds = localRect();
    const Rect icon = painter.snappedRect({std::round((bounds.width - m_glyphSize) / 2),
                                          std::round((bounds.height - m_glyphSize) / 2), m_glyphSize, m_glyphSize});
    const bool active = window && window->isActive();
    const Color ink = window_controls::inkColor(dark, active || m_hovered);
    sk_sp<SkImage> image = IconLoader::instance().glyph(m_glyph, icon.width, ink);
    painter.save();
    painter.multiplyOpacity(isEnabled() ? 1.0 : 0.35);
    painter.drawImage(image.get(), icon.x, icon.y);
    painter.restore();
}

void HeaderButton::paint(Painter& painter)
{
    if (m_windowControl) {
        paintWindowControl(painter);
        return;
    }
    if (hasVisibleFocus())
        painter.drawRoundedRect(localRect(), {Theme::current().smallRadius}, {0, 0, 0, 0}, 2,
                                color(ColorId::ButtonFocusRing));
    if (m_segment) {
        paintSegment(painter);
        return;
    }
    const Window* window = this->window();
    // The header's mode, which a window may set apart from the theme.
    const bool dark = window ? window->headerDarkMode() : Theme::current().darkMode;
    const Color tint = ColorProvider::forMode(dark).get(ColorId::HeaderButtonTint);
    const Rect box = painter.deviceRect(localRect());
    // The icon at whole logical pixels in the button, then snapped onto the
    // device grid as Icon snaps it.
    const double iconSize = m_glyph.empty() ? kArtwork : m_glyphSize;
    const RectF bounds = localRect();
    const Rect icon = painter.snappedRect({std::round((bounds.width - iconSize) / 2),
                                          std::round((bounds.height - iconSize) / 2), iconSize, iconSize});

    // The plate keeps the icon's parity, so both stay centred on the same pixel.
    const bool pressed = m_pressed || m_checked;
    if (isEnabled() && (pressed || m_hovered || m_highlighted)) {
        const PlateAlphas& alphas = dark ? m_dark : m_light;
        const double alpha = pressed ? alphas.pressed : alphas.hovered;
        const int margin = int(std::lround(m_size * 0.1 * painter.scale()));
        int plate = std::min(box.width, box.height) - 2 * margin;
        if ((plate - icon.width) % 2 != 0)
            plate -= 1;
        const double plateRadius = std::min(plate / 2.0, Theme::current().mediumRadius * painter.scale());
        painter.fillDeviceRoundedRect({icon.x + (icon.width - plate) / 2, icon.y + (icon.height - plate) / 2,
                                       plate, plate},
                                      plateRadius, tint.withAlpha(alpha));
    }

    const std::string artworkName = currentArtwork();
    if (artworkName.empty() && m_glyph.empty())
        return;
    const double opacity = !isEnabled() ? 0.35 : (window && window->isActive()) ? 1.0 : 0.6;
    const int side = icon.width;
    const Color ink = m_glyphColor.value_or(tint);
    sk_sp<SkImage> image = m_glyph.empty()
            ? IconLoader::instance().glyph("window-" + artworkName, side, ink)
            : IconLoader::instance().glyph(m_glyph, side, ink);
    painter.save();
    painter.multiplyOpacity(opacity);
    painter.drawImage(image.get(), icon.x, icon.y);
    painter.restore();
}

bool HeaderButton::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier || !isEnabled() || m_windowControl
        || (event.key != key::Space && event.key != key::Return && event.key != key::KeypadEnter))
        return false;
    if (!event.repeat && onClicked) {
        auto action = onClicked;
        action();
    }
    return true;
}

void HeaderButton::pointerEnter()
{
    m_hovered = true;
    requestPaint();
}

void HeaderButton::pointerLeave()
{
    m_hovered = false;
    requestPaint();
}

void HeaderButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left)
        return;
    m_pressed = true;
    requestPaint();
}

void HeaderButton::pointerRelease(const PointerEvent& event)
{
    if (!m_pressed)
        return;
    m_pressed = false;
    requestPaint();
    if (localRect().contains(event.position) && onClicked)
        onClicked();
}

} // namespace tilanux::ui
