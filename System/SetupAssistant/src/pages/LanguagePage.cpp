// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "Preselection.h"

#include "base/I18n.h"
#include "tilanux/locale/Locale.h"
#include "ui/Theme.h"

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

static constexpr double kLanguageRowsShown = 6;

LanguagePage::LanguagePage(locale::Locale& locale, const OfferedLanguageCatalog& catalog, const SetupHints& hints)
    : m_locale(locale)
    , m_catalog(catalog)
{
    setThemeIcon("preferences-desktop-locale");
    // The installer's hint first, else the language the system has now;
    // either is only shown chosen until the user continues.
    m_selected = hintedLanguage(m_catalog.languages, hints.language);
    if (!m_selected)
        m_selected = hintedLanguage(m_catalog.languages, m_locale.localeVariable("LANG"));
    if (!m_selected && !m_catalog.languages.empty())
        m_selected = 0;

    m_card = content()->addChild<AssistantCard>();
    m_list = addChoiceList(m_card, ChoiceRow::kHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        choice->setTitle(m_catalog.languages[row].name);
        choice->setSelected(m_selected == row);
        choice->setSeparatorVisible(row + 1 < m_catalog.languages.size());
        choice->onClicked = [this, row] { select(row); };
    };
    m_list->selectedRow = [this] { return m_selected; };
    m_list->onSelect = [this](size_t row) { select(row); };
    m_list->setRowCount(m_catalog.languages.size());
    if (m_selected)
        m_list->reveal(*m_selected);

    // A catalog that could not be read offers nothing rather than a guess.
    m_unavailable = assistant::addLabel(content(), {}, 13);
    m_unavailable->setWrap(true);
    retranslate();
}

const OfferedLanguage* LanguagePage::selected() const
{
    return m_selected ? &m_catalog.languages[*m_selected] : nullptr;
}

void LanguagePage::apply(AppliedCallback done)
{
    const OfferedLanguage* language = selected();
    if (!language) {
        done(tr("No language is chosen."));
        return;
    }
    m_locale.setLanguage(language->locale, std::move(done));
}

void LanguagePage::retranslate()
{
    setTitle(tr("Welcome to Tilanux"));
    setSubtitle(tr("Choose the language Tilanux uses."));
    m_list->setAccessibleName(tr("Language"));
    m_unavailable->setText(m_catalog.ok() ? std::string()
                                          : tr("The list of languages could not be read.") + std::string("\n")
                                                    + m_catalog.error);
    m_list->reload();
}

void LanguagePage::focusFirst()
{
    m_list->setFocus(FocusReason::Keyboard);
}

double LanguagePage::contentHeight(double width) const
{
    if (!m_catalog.ok())
        return m_unavailable->heightForWidth(width);
    return kLanguageRowsShown * ChoiceRow::kHeight;
}

void LanguagePage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setVisible(m_catalog.ok());
    m_card->setGeometry(bounds);
    m_list->setGeometry(m_card->localRect());
    m_unavailable->setVisible(!m_catalog.ok());
    m_unavailable->setColor(Theme::current().disabledText);
    m_unavailable->setGeometry(bounds);
}

void LanguagePage::select(size_t row)
{
    m_list->setFocus();
    if (row >= m_catalog.languages.size() || m_selected == row)
        return;
    m_selected = row;
    m_list->reload();
    if (onChanged)
        onChanged();
}

} // namespace tilanux::setup
