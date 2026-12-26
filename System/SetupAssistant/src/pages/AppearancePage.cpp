// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "FirstAccount.h"
#include "base/I18n.h"
#include "tilanux/appearance/Appearance.h"

#include <chrono>

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

// Only detects a service that never reports the change.
static constexpr std::chrono::milliseconds kAppliedDeadline {10000};

AppearancePage::AppearancePage(appearance::Appearance& appearance, FirstAccount& firstAccount)
    : m_appearance(appearance)
    , m_firstAccount(firstAccount)
{
    setThemeIcon("preferences-desktop-theme");
    m_dark = m_appearance.darkMode();
    m_card = content()->addChild<AssistantCard>();
    m_list = addChoiceList(m_card, ChoiceRow::kHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const bool dark = row == 1;
        choice->setIconName(dark ? "weather-clear-night" : "weather-clear");
        choice->setTitle(dark ? tr("Dark") : tr("Light"));
        choice->setSelected(dark == m_dark);
        choice->setSeparatorVisible(row == 0);
        choice->onClicked = [this, dark] { select(dark); };
    };
    m_list->selectedRow = [this]() -> std::optional<size_t> { return size_t(m_dark ? 1 : 0); };
    m_list->onSelect = [this](size_t row) { select(row == 1); };
    m_list->setRowCount(2);

    m_deadline.setSingleShot(true);
    m_deadline.onTimeout = [this] {
        if (!m_applied)
            return;
        AppliedCallback done = std::move(m_applied);
        m_applied = {};
        done(tr("The appearance service did not confirm the change."));
    };
    // The service's values arrive once it is found; until the user chooses,
    // the mode shown chosen is the one in use.
    m_changed = m_appearance.changed.connect([this] {
        if (!m_applied && !m_chosen && m_appearance.isAvailable() && m_appearance.darkMode() != m_dark) {
            m_dark = m_appearance.darkMode();
            m_list->reload();
        }
        settle();
    });
    retranslate();
}

bool AppearancePage::canContinue() const
{
    return !m_applied;
}

void AppearancePage::apply(AppliedCallback done)
{
    if (!m_appearance.isAvailable()) {
        done(tr("The appearance service is not running."));
        return;
    }
    // Then the account setup created: AccountsService keeps the choice with
    // the account, and its first session adopts it.
    const bool dark = m_dark;
    AppliedCallback forAccount = [weak = m_weak.getWeakPtr(), dark, done = std::move(done)](const std::string& error) {
        if (!weak)
            return;
        if (!error.empty()) {
            done(error);
            return;
        }
        weak->m_firstAccount.setInitialDarkMode(dark, [weak, done](const std::string& error) {
            if (weak)
                done(error);
        });
    };
    if (m_appearance.darkMode() == m_dark) {
        forAccount({});
        return;
    }
    // The service owns the setting and reports it once changed; success is
    // only what it reports.
    m_applied = std::move(forAccount);
    m_deadline.start(kAppliedDeadline);
    m_appearance.setDarkMode(m_dark);
    if (onChanged)
        onChanged();
}

void AppearancePage::settle()
{
    if (!m_applied || !m_appearance.isAvailable() || m_appearance.darkMode() != m_dark)
        return;
    m_deadline.stop();
    AppliedCallback done = std::move(m_applied);
    m_applied = {};
    done({});
}

void AppearancePage::retranslate()
{
    setTitle(tr("Choose Your Look"));
    setSubtitle(tr("Light or dark, for windows, menus and the Dock."));
    m_list->setAccessibleName(tr("Appearance"));
    m_list->reload();
}

void AppearancePage::focusFirst()
{
    m_list->setFocus(FocusReason::Keyboard);
}

double AppearancePage::contentHeight(double) const
{
    return 2 * ChoiceRow::kHeight;
}

void AppearancePage::layoutContent()
{
    m_card->setGeometry(content()->localRect());
    m_list->setGeometry(m_card->localRect());
}

void AppearancePage::select(bool dark)
{
    m_list->setFocus();
    if (dark == m_dark || m_applied)
        return;
    m_chosen = true;
    m_dark = dark;
    m_list->reload();
    if (onChanged)
        onChanged();
}

} // namespace tilanux::setup
