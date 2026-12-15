// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Widgets.h"
#include "Icons.h"

#include "ui/Application.h"
#include "ui/Icon.h"
#include "ui/CellLayout.h"
#include "ui/ScrollBar.h"
#include "ui/ScrollView.h"
#include "ui/Theme.h"
#include "ui/Window.h"

#include <cmath>

using namespace tilanux::ui;
using namespace std::chrono_literals;

namespace views
{

void registerGlyphs()
{
    static bool registered = false;
    if (registered)
        return;
    registered = true;
    for (const auto& [name, svg] : embeddedIcons())
        Icon::registerGlyph(glyph(std::string(name)), std::string(svg));
}

std::string glyph(const std::string& name)
{
    return "vp-" + name;
}

Label* addLabel(View* parent, std::string text, double pointSize, std::optional<ColorRecipe> color, int weight)
{
    auto* label = parent->addChild<Label>(std::move(text));
    if (pointSize > 0)
        label->setFontSize(points(pointSize));
    if (color)
        label->setColor(color);
    if (weight)
        label->setWeight(weight);
    label->setElide(Label::Elide::None);
    return label;
}

void setTabular(Label* label)
{
    label->setFontFeatures({{"tnum", 1}});
}

bool compositorGlass()
{
    const Application* application = Application::instance();
    return application && application->platform() == Application::Platform::Wayland;
}

void paintPlate(Painter& painter, const RectF& rect, double radius)
{
    const Corners corners = Theme::current().continuousCorners ? Corners::Continuous : Corners::Circular;
    const Color hairline = white(0.12);
    if (compositorGlass()) {
        // The compositor's glass is the body; only the hairline is ours.
        painter.drawRoundedRect(rect, {radius, 0, corners}, Color{0, 0, 0, 0}, 1 / painter.scale(), hairline);
        return;
    }
    painter.drawRoundedRect(rect, {radius, 0, corners}, rgba(0.1, 0.1, 0.11, 0.85), 1 / painter.scale(), hairline);
}

void paintSeparator(Painter& painter, double x, double y, double width, Color color)
{
    painter.drawRoundedRect({x, y, width, 1 / painter.scale()}, {0, 0, Corners::Circular}, color);
}

void darkenBars(ScrollView* view)
{
    for (const auto& child : view->children()) {
        if (auto* bar = dynamic_cast<ScrollBar*>(child.get()))
            bar->setDarkMode(true);
    }
}

ControlButton::ControlButton(std::string icon, double size, double iconSize)
    : m_glyph(addChild<Icon>(icon.empty() ? std::string() : glyph(icon), iconSize))
    , m_icon(std::move(icon))
    , m_size(size)
    , m_iconSize(iconSize)
{
    m_glyph->setColor(white());

}

void ControlButton::setIcon(std::string icon)
{
    if (m_icon == icon)
        return;
    m_icon = std::move(icon);
    m_glyph->setIconName(m_icon.empty() ? std::string() : glyph(m_icon));
}

void ControlButton::setChecked(bool checked)
{
    if (m_checked == checked)
        return;
    m_checked = checked;
    requestPaint();
}

void ControlButton::enabledChanged()
{
    ActionButton::enabledChanged();
    setOpacity(isEnabled() ? 1 : 0.4);
}

void ControlButton::layout()
{
    const RectF rect = localRect();
    m_glyph->setGeometry({rounding::centeredStart(rect.width, m_iconSize), rounding::centeredStart(rect.height, m_iconSize),
                          m_iconSize, m_iconSize});
}

void ControlButton::paint(Painter& painter)
{
    const RectF rect = localRect();
    ActionButton::paint(painter);
    const double alpha = isPressed() ? 0.22 : isHovered() || m_checked ? 0.12 : 0;
    if (alpha > 0)
        painter.drawRoundedRect(rect, {rect.height / 2, 0, Corners::Circular}, white(alpha));
}

PillButton::PillButton(std::string text, bool prominent)
    : m_label(addLabel(this, std::move(text), 0, white(), 500))
    , m_prominent(prominent)
{
    setAccessibleName(m_label->text());
}

void PillButton::setText(std::string text)
{
    setAccessibleName(text);
    m_label->setText(std::move(text));
    requestLayout();
}

void PillButton::setProminent(bool prominent)
{
    if (m_prominent == prominent)
        return;
    m_prominent = prominent;
    requestPaint();
}

SizeF PillButton::sizeHint() const
{
    return {m_label->sizeHint().width + 24, 28};
}

void PillButton::layout()
{
    // The content item fills the button; the text is centred in it, unsnapped.
    m_label->setTextAlignment(Label::TextAlignment::Center);
    m_label->setVerticallyCentered(true);
    m_label->setGeometry(localRect());
}

void PillButton::paint(Painter& painter)
{
    const RectF rect = localRect();
    // Softly rectangular, like the buttons of the rest of the desktop.
    const double radius = Theme::current().mediumRadius;
    const Color highlight = Theme::current().highlight;
    Color fill;
    if (m_prominent)
        fill = highlight.withAlpha(isPressed() ? 0.8 * highlight.a / 255.0 : highlight.a / 255.0);
    else
        fill = white(isPressed() ? 0.3 : isHovered() ? 0.24 : 0.16);
    painter.drawRoundedRect(rect, {radius, 0, Corners::Circular}, fill);
    ActionButton::paint(painter);
}

Tween::Tween(double value, std::chrono::milliseconds duration, Animation::Easing easing)
    : m_duration(duration)
    , m_easing(easing)
    , m_value(value)
    , m_from(value)
    , m_to(value)
{
}

Tween::~Tween() = default;

bool Tween::isRunning() const
{
    return m_animation && m_animation->isRunning();
}

void Tween::jumpTo(double value)
{
    if (m_animation)
        m_animation->stop();
    m_from = m_to = m_value = value;
    if (onUpdate)
        onUpdate();
}

void Tween::setTarget(View* owner, double target)
{
    if (target == m_to)
        return;
    Window* window = owner ? owner->window() : nullptr;
    if (!window) {
        jumpTo(target);
        return;
    }
    if (!m_animation || m_window != window) {
        m_animation = std::make_unique<Animation>(window);
        m_window = window;
        m_animation->setDuration(m_duration);
        m_animation->setEasing(m_easing);
        m_animation->onUpdate = [this](double t) {
            m_value = m_from + (m_to - m_from) * t;
            if (onUpdate)
                onUpdate();
        };
    }
    m_animation->stop();
    m_from = m_value;
    m_to = target;
    m_animation->start();
}

} // namespace views
