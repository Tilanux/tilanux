// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/Icon.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using namespace tilanux::ui::assistant;
using tilanux::i18n::format;
using tilanux::i18n::tr;

static constexpr double kBadgeSize = 72;
static constexpr double kBadgeGlyph = 32;
// Over and under the error's text; kCardPadding beside it.
static constexpr double kErrorPadding = 16;
// A filled circle with a white glyph, for how it ended.
class Badge : public View
{
public:
    Badge(const char* glyph, Color color)
        : m_color(color)
    {
        m_glyph = addChild<Icon>(glyph, kBadgeGlyph);
        m_glyph->setColor(Color::rgb(0xFFFFFF));
    }

protected:
    void layout() override
    {
        const RectF bounds = localRect();
        m_glyph->setGeometry({rounding::centeredStart(bounds.width, kBadgeGlyph),
                              rounding::centeredStart(bounds.height, kBadgeGlyph), kBadgeGlyph, kBadgeGlyph});
    }

    void paint(Painter& painter) override
    {
        painter.fillEllipse(localRect(), m_color);
    }

private:
    Color m_color;
    Icon* m_glyph;
};

ResultPage::ResultPage()
    : AssistantPage(Kind::Hero)
{
    m_card = content()->addChild<AssistantCard>();
    m_error = addLabel(m_card, {}, 12);
    m_error->setWrap(true);
    m_error->setWrapAnywhere(true);
    m_error->setMaximumLineCount(8);
    m_error->setElide(Label::Elide::Right);
}

void ResultPage::setBadge(const char* glyph, Color color)
{
    setIcon(std::make_unique<Badge>(glyph, color), kBadgeSize, kBadgeSize);
}

void ResultPage::setSucceeded()
{
    setBadge("check", accent::green);
    setTitle(tr("Tilanux Is Installed"));
    setSubtitle(tr("Restart the computer and remove the installation medium to start using Tilanux."));
    m_error->setText({});
    requestLayout();
}

void ResultPage::setFailed(const std::string& error)
{
    setBadge("close", accent::red);
    setTitle(tr("The Installation Failed"));
    setSubtitle(format(tr("Tilanux could not be installed. The details are in {path}."),
                       {{"path", "/var/log/tilanux-installer.log"}}));
    m_error->setText(error);
    requestLayout();
}

double ResultPage::contentHeight(double width) const
{
    if (m_error->text().empty())
        return 0;
    return m_error->heightForWidth(width - 2 * kCardPadding) + 2 * kErrorPadding;
}

void ResultPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setVisible(!m_error->text().empty());
    m_card->setGeometry(bounds);
    m_error->setColor(Theme::current().disabledText);
    m_error->setGeometry(bounds.adjusted(kCardPadding, kErrorPadding, -kCardPadding, -kErrorPadding));
}
