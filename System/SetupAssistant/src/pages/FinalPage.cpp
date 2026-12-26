// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/Icon.h"
#include "ui/TextField.h"

#include <iterator>
#include <memory>
#include <utility>

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

static constexpr double kFieldHeight = 30;
static constexpr double kFieldGap = 16;

FinalPage::FinalPage()
{
    setThemeIcon("emblem-default");
    m_card = content()->addChild<AssistantCard>();
    m_password = content()->addChild<TextField>();
    // Typed only into this field, for the handoff; never written or logged.
    m_password->setEchoMode(TextField::EchoMode::Password);
    m_password->setVisible(false);
    m_password->onTextChanged = [this] {
        if (onChanged)
            onChanged();
    };
    retranslate();
}

void FinalPage::setCompletion(bool available, bool needsPassword, const std::string& userName)
{
    m_available = available;
    m_needsPassword = available && needsPassword;
    m_userName = userName;
    m_password->setVisible(m_needsPassword);
    m_password->setEnabled(m_needsPassword);
    if (!m_needsPassword)
        m_password->setText({});
    retranslate();
}

PasswordBuffer FinalPage::takePassword()
{
    std::string typed = m_password->text();
    m_password->setText({});
    return PasswordBuffer::take(typed);
}

bool FinalPage::canContinue() const
{
    return m_available && (!m_needsPassword || !m_password->text().empty());
}

void FinalPage::setSummary(const Summary& summary)
{
    m_summary = summary;
    retranslate();
}

void FinalPage::apply(AppliedCallback done)
{
    done({});
}

void FinalPage::retranslate()
{
    setTitle(tr("Ready to Finish"));
    if (m_needsPassword) {
        // TRANSLATORS: {name} is the account name. The password signs the account in when setup finishes.
        setSubtitle(i18n::format(tr("Review what setup configured, then enter the password of {name} to sign in."),
                                 {{"name", m_userName}}));
    } else {
        setSubtitle(tr("Review what setup configured."));
    }
    m_password->setPlaceholder(tr("Password"));
    m_password->setAccessibleName(tr("Password"));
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
    if (m_needsPassword)
        m_password->setFocus(FocusReason::Keyboard);
}

double FinalPage::itemsHeight(double width) const
{
    double height = 0;
    for (const SummaryItem* item : m_items)
        height += item->heightForWidth(width);
    return height;
}

double FinalPage::contentHeight(double width) const
{
    return itemsHeight(width) + (m_needsPassword ? kFieldGap + kFieldHeight : 0);
}

void FinalPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    const double items = itemsHeight(bounds.width);
    m_card->setGeometry({0, 0, bounds.width, m_needsPassword ? items : bounds.height});
    m_password->setGeometry({0, items + kFieldGap, bounds.width, kFieldHeight});
    double y = 0;
    for (SummaryItem* item : m_items) {
        const double height = item->heightForWidth(bounds.width);
        item->setGeometry({0, y, bounds.width, height});
        y += height;
    }
}

} // namespace tilanux::setup
