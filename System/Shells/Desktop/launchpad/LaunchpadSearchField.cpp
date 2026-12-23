// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "Shells/Desktop/launchpad/LaunchpadSearchField.h"

#include <algorithm>
#include <cmath>

#include "base/I18n.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Path.h"

using tilanux::i18n::tr;

namespace tilanux::shell {

static const ui::Color kWhite {255, 255, 255, 255};
static constexpr double kCornerRadius = 6.0;

class LaunchpadSearchField::Field final : public ui::TextField
{
public:
    explicit Field(LaunchpadSearchField *owner)
        : m_owner(owner)
    {
    }

protected:
    void focusIn(ui::FocusReason reason) override
    {
        ui::TextField::focusIn(reason);
        m_owner->focusChanged(true);
    }

    void focusOut() override
    {
        ui::TextField::focusOut();
        m_owner->focusChanged(false);
    }

    bool keyPress(const ui::KeyEvent &event) override
    {
        switch (event.key) {
        case ui::key::Escape:
        case ui::key::Up:
        case ui::key::Down:
        case ui::key::Return:
        case ui::key::KeypadEnter:
            if (m_owner->onKey && m_owner->onKey(event.key))
                return true;
            break;
        default:
            break;
        }
        return ui::TextField::keyPress(event);
    }

    void textInput(const ui::TextInputEvent &event) override
    {
        ui::TextField::textInput(event);
        m_owner->updatePlaceholder();
    }

private:
    LaunchpadSearchField *m_owner;
};

LaunchpadSearchField::LaunchpadSearchField()
{
    setName("launchpad-search");
    m_field = addChild<Field>(this);
    m_field->setFrameVisible(false);
    m_field->setTextColor(kWhite);
    m_field->setSelectByMouse(true);
    m_field->onTextChanged = [this] {
        updatePlaceholder();
        if (onTextChanged)
            onTextChanged();
    };

    m_placeholder = addChild<ui::View>();
    m_placeholder->setOpacity(0.6);
    m_glyph = m_placeholder->addChild<ui::Icon>("search");
    m_glyph->setColor(kWhite);
    m_label = m_placeholder->addChild<ui::Label>(tr("Search"));
    m_label->setColor(kWhite);
}

LaunchpadSearchField::~LaunchpadSearchField() = default;

const std::string &LaunchpadSearchField::text() const
{
    return m_field->text();
}

void LaunchpadSearchField::setText(std::string text)
{
    m_field->setText(std::move(text));
}

bool LaunchpadSearchField::hasFieldFocus() const
{
    return m_field->hasFocus();
}

void LaunchpadSearchField::focusField()
{
    m_field->setFocus();
}

void LaunchpadSearchField::retranslate()
{
    m_label->setText(tr("Search"));
    layoutPlaceholder();
}

void LaunchpadSearchField::setMetrics(const LaunchpadMetrics &metrics)
{
    if (metrics == m_metrics)
        return;
    m_metrics = metrics;
    m_field->setFontSize(metrics.labelPixelSize);
    m_label->setFontSize(metrics.labelPixelSize);
    m_glyph->setSize(metrics.searchIconSize);
    requestLayout();
}

void LaunchpadSearchField::focusChanged(bool focused)
{
    if (focused == m_focused)
        return;
    m_focused = focused;
    requestLayout();

    ui::Window *animating = m_animated ? window() : nullptr;
    const double progress = focused ? 1 : 0;
    m_focusTween.start(animating, m_focusProgress, progress, std::chrono::milliseconds(220), easing::outCubic,
                       [this](double value) {
                           m_focusProgress = value;
                           layoutPlaceholder();
                       });
    m_opacityTween.start(animating, m_backgroundOpacity, focused ? 0.22 : 0.13, std::chrono::milliseconds(200),
                         easing::outCubic, [this](double value) {
                             m_backgroundOpacity = value;
                             requestPaint();
                         });
    m_glyphTween.start(animating, m_glyphScale, focused ? 1.1 : 1.0, std::chrono::milliseconds(260),
                       easing::outBack, [this](double value) {
                           m_glyphScale = value;
                           m_glyph->setTransform({{}, value});
                       });
    requestPaint();
}

void LaunchpadSearchField::updatePlaceholder()
{
    const bool visible = m_field->text().empty() && m_field->preedit().empty();
    if (visible == m_label->isVisible())
        return;
    m_label->setVisible(visible);
    layoutPlaceholder();
}

void LaunchpadSearchField::layoutPlaceholder()
{
    const double height = geometry().height;
    const double iconSize = m_metrics.searchIconSize;
    ui::SizeF label = m_label->sizeHint();
    label.width = std::ceil(label.width);
    const double width = iconSize + (m_label->isVisible() ? m_metrics.searchIconGap + label.width : 0);
    const double centred = (geometry().width - width) / 2;
    const double margin = 12;
    const double x = std::round(centred + (margin - centred) * m_focusProgress);
    m_placeholder->setGeometry({x, 0, width, height});
    m_glyph->setGeometry({0, (height - iconSize) / 2, iconSize, iconSize});
    m_label->setGeometry({iconSize + m_metrics.searchIconGap, (height - label.height) / 2, label.width,
                          label.height});
}

void LaunchpadSearchField::layout()
{
    const ui::RectF bounds = localRect();
    const double margin = 12;
    m_field->setTextMargins(m_focused ? margin + m_metrics.searchIconSize + m_metrics.searchIconGap : margin,
                            margin);
    m_field->setGeometry(bounds);
    layoutPlaceholder();
}

void LaunchpadSearchField::paint(ui::Painter &painter)
{
    const ui::RectF bounds = localRect();
    const double borderWidth = 1.0 / painter.scale();
    const double radius = std::min(kCornerRadius, bounds.height / 2);
    const ui::Color border = kWhite.withAlpha(m_focused ? 0.42 : 0.24);
    painter.drawRoundedRect(bounds, {radius, 0, ui::Corners::Continuous},
                            kWhite.withAlpha(m_backgroundOpacity), borderWidth, border);
}

} // namespace tilanux::shell
