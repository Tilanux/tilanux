// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/Icon.h"
#include "ui/ListView.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using tilanux::i18n::tr;

// Half a row at a list's end says that it scrolls.
static constexpr double kLanguageRowsShown = 6.5;
LanguagePage::LanguagePage()
{
    setIcon(std::make_unique<ThemeIcon>("preferences-desktop-locale", 104), 104, 104);

    m_selected = installerLanguageFor(sessionLanguage());
    m_card = content()->addChild<Card>();
    m_list = addChoiceList(m_card, ChoiceRow::kHeight);
    retranslate();
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        choice->setTitle(installerLanguages()[row].name);
        choice->setSelected(row == m_selected);
        choice->setSeparatorVisible(row + 1 < installerLanguages().size());
        choice->onClicked = [this, row] { select(row); };
    };
    m_list->selectedRow = [this] { return m_selected; };
    m_list->onSelect = [this](size_t row) { select(row); };
    m_list->setRowCount(installerLanguages().size());
    m_list->reveal(m_selected);
}

const InstallerLanguage& LanguagePage::selectedLanguage() const
{
    return installerLanguages()[m_selected];
}

void LanguagePage::retranslate()
{
    setTitle(tr("Choose Your Language"));
    m_list->setAccessibleName(tr("Choose Your Language"));
}

double LanguagePage::contentHeight() const
{
    return kLanguageRowsShown * ChoiceRow::kHeight;
}

void LanguagePage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_card->setGeometry(bounds);
    m_list->setGeometry(m_card->localRect());
}

void LanguagePage::focusList()
{
    m_list->setFocus();
}

void LanguagePage::select(size_t row)
{
    focusList();
    if (row == m_selected || row >= installerLanguages().size())
        return;
    m_selected = row;
    m_list->reload();
    if (onSelectionChanged)
        onSelectionChanged();
}
