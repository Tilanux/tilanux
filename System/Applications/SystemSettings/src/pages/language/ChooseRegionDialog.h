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

class Region;

// Every region, searched as it is typed, the current one checked; Choose
// makes the checked one the session's region.
class ChooseRegionDialog : public FormDialog
{
public:
    ChooseRegionDialog(SettingsWindow& parent, Region& region);

private:
    void updateRows();
    void updateStates();
    void select(const std::string& code);

    Region& m_region;
    std::vector<tilanux::base::Subscription> m_subscriptions;
    tilanux::base::Timer m_searchTimer;
    tilanux::ui::SearchField* m_search;
    tilanux::ui::ScrollView* m_scroll;
    tilanux::ui::ColumnLayout* m_rows;
    tilanux::ui::Label* m_empty;
    tilanux::ui::DialogButton* m_choose;
    std::string m_selectedCode;
    bool m_revealSelection = true;
};

} // namespace settings
