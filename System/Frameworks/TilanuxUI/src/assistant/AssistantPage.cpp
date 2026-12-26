// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/AssistantPage.h"

#include "ui/CellLayout.h"
#include "ui/Icon.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace tilanux::ui {

using namespace assistant;

// From the top of the window to a page's icon.
static constexpr double kTopMargin = 28;
// Between a page's header and its content.
static constexpr double kContentGap = 20;
// The column of titles and subtitles too long for kContentWidth.
static constexpr double kWideColumnWidth = 720;

AssistantPage::AssistantPage(Kind kind)
    : m_kind(kind)
{
    const bool hero = kind == Kind::Hero;
    m_title = addLabel(this, {}, hero ? 28 : 26, 600);
    m_title->setLetterSpacing(hero ? -0.5 : -0.4);
    m_title->setTextAlignment(Label::TextAlignment::Center);
    m_title->setWrap(true);
    m_subtitle = addLabel(this, {}, 14);
    m_subtitle->setTextAlignment(Label::TextAlignment::Center);
    m_subtitle->setWrap(true);
    m_subtitle->setVisible(false);
    m_content = addChild<View>();
}

void AssistantPage::setIcon(std::unique_ptr<View> icon, double width, double height)
{
    if (m_icon)
        takeChild(m_icon);
    m_icon = icon.get();
    m_iconWidth = width;
    m_iconHeight = height;
    addChild(std::move(icon));
    requestLayout();
}

void AssistantPage::setThemeIcon(const std::string& name)
{
    setIcon(std::make_unique<ThemeIcon>(name, kIconSize), kIconSize, kIconSize);
}

void AssistantPage::setTitle(std::string title)
{
    m_title->setText(std::move(title));
    requestLayout();
}

void AssistantPage::setSubtitle(std::string subtitle)
{
    m_subtitle->setText(std::move(subtitle));
    m_subtitle->setVisible(!m_subtitle->text().empty());
    requestLayout();
}

double AssistantPage::heightForWidth(double width) const
{
    const double column = std::min(kWideColumnWidth, width - 2 * kWindowMargin);
    double height = kTopMargin + m_title->heightForWidth(column);
    if (m_icon)
        height += m_iconHeight + 14;
    if (m_subtitle->isVisible())
        height += 4 + m_subtitle->heightForWidth(column);
    const double body = contentHeight(std::min(contentWidth(), width - 2 * kWindowMargin));
    return height + (body > 0 ? kContentGap + body : 0);
}

void AssistantPage::layout()
{
    const double width = geometry().width;
    const double available = width - 2 * kWindowMargin;
    const double column = std::min(kWideColumnWidth, available);
    const double left = rounding::centeredStart(width, column);
    const double spare = std::max(0.0, geometry().height - heightForWidth(width));
    double y = kTopMargin;
    if (m_kind == Kind::Hero)
        y += std::round(spare / 2);
    if (m_icon) {
        m_icon->setGeometry({rounding::centeredStart(width, m_iconWidth), y, m_iconWidth, m_iconHeight});
        y += m_iconHeight + 14;
    }
    const double title = m_title->heightForWidth(column);
    m_title->setGeometry({left, y, column, title});
    y += title;
    if (m_subtitle->isVisible()) {
        y += 4;
        const double height = m_subtitle->heightForWidth(column);
        m_subtitle->setColor(Theme::current().disabledText);
        m_subtitle->setGeometry({left, y, column, height});
        y += height;
    }
    if (m_kind == Kind::Task)
        y += std::round(spare / 2);
    const double body = std::min(contentWidth(), available);
    const double height = contentHeight(body);
    if (height > 0)
        y += kContentGap;
    m_content->setGeometry({rounding::centeredStart(width, body), y, body, height});
    layoutContent();
}

} // namespace tilanux::ui
