// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/Icon.h"

#include <iterator>
#include <memory>
#include <utility>

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

FinalPage::FinalPage()
{
    setThemeIcon("emblem-default");
    m_card = content()->addChild<AssistantCard>();
    retranslate();
}

void FinalPage::setSummary(const Summary& summary)
{
    m_summary = summary;
    retranslate();
}

void FinalPage::apply(AppliedCallback done)
{
    // Unreachable while canContinue() is false: completing setup needs the
    // created account and the handoff, which this step does not have yet.
    done(tr("Setup cannot be completed yet."));
}

void FinalPage::retranslate()
{
    setTitle(tr("Ready to Finish"));
    setSubtitle(tr("Review what setup configured."));
    const std::pair<const char*, std::string> rows[] = {
            {"preferences-desktop-locale", m_summary.language},
            {"preferences-desktop-keyboard", m_summary.region + (m_summary.keyboard.empty() ? "" : " · ")
                                                     + m_summary.keyboard},
            {"network-wireless", m_summary.network.empty() ? std::string(tr("Not connected")) : m_summary.network},
            {"system-users", m_summary.account},
            {"computer", m_summary.computer},
            {"preferences-system-time", m_summary.timeZone},
            {"preferences-desktop-theme", m_summary.appearance},
    };
    const char* titles[] = {tr("Language"),     tr("Region and Keyboard"), tr("Network"),   tr("Account"),
                            tr("Computer Name"), tr("Time Zone"),          tr("Appearance")};
    if (m_items.empty()) {
        for (size_t i = 0; i < std::size(rows); ++i) {
            auto* item = m_card->addChild<SummaryItem>();
            auto picture = std::make_unique<ThemeIcon>(rows[i].first, SummaryItem::kPictureSize);
            item->setPicture(std::move(picture));
            m_items.push_back(item);
        }
    }
    for (size_t i = 0; i < m_items.size(); ++i) {
        m_items[i]->setText(titles[i], rows[i].second);
        m_items[i]->setSeparatorVisible(i + 1 < m_items.size());
    }
    requestLayout();
}

void FinalPage::focusFirst()
{
}

double FinalPage::contentHeight(double width) const
{
    double height = 0;
    for (const SummaryItem* item : m_items)
        height += item->heightForWidth(width);
    return height;
}

void FinalPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setGeometry(bounds);
    double y = 0;
    for (SummaryItem* item : m_items) {
        const double height = item->heightForWidth(bounds.width);
        item->setGeometry({0, y, bounds.width, height});
        y += height;
    }
}

} // namespace tilanux::setup
