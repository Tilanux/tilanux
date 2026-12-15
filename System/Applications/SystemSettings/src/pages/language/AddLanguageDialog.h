// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

#include "base/Signal.h"
#include "base/Timer.h"
#include "widgets/FormDialog.h"

namespace tilanux::ui {
class SearchField;
class ColumnLayout;
class DialogButton;
class Label;
class ScrollView;
}

namespace settings {

class Footnote;
class Language;

// The catalog of languages not yet preferred, searched as it is typed; the
// chosen one is added at the end of the preferred languages.
class AddLanguageDialog : public FormDialog
{
public:
    AddLanguageDialog(SettingsWindow& parent, Language& language);

private:
    void updateRows();
    void updateStates();
    void select(const std::string& code);

    Language& m_language;
    std::vector<tilanux::base::Subscription> m_subscriptions;
    tilanux::base::Timer m_searchTimer;
    tilanux::ui::SearchField* m_search;
    tilanux::ui::ScrollView* m_scroll;
    tilanux::ui::ColumnLayout* m_rows;
    tilanux::ui::Label* m_empty;
    Footnote* m_error;
    tilanux::ui::DialogButton* m_cancel;
    tilanux::ui::DialogButton* m_add;
    std::string m_selectedCode;
    bool m_adding = false;
};

} // namespace settings
