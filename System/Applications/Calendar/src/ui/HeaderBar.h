// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <base/Signal.h>
#include <ui/View.h>

#include <functional>
#include <string>
#include <vector>

namespace tilanux::ui {
class CardButton;
class HeaderButton;
class HeaderButtonGroup;
class Icon;
class Label;
class SearchField;
class SegmentedControl;
}

class CalendarWindow;

// The title bar's tools: the sidebar button at the start, the view switch in
// the middle, search at the end.
class HeaderBar : public tilanux::ui::View
{
public:
    explicit HeaderBar(CalendarWindow* window);
    ~HeaderBar() override;

    // Where the window buttons go from the top: on the title's capitals.
    double buttonsTopMargin() const;
    tilanux::ui::SearchField* searchField() const { return m_search; }
    tilanux::ui::HeaderButton* sidebarButton() const { return m_sidebarButton; }

    std::function<void(const std::string& text)> onSearchChanged;

protected:
    void layout() override;

private:
    CalendarWindow* m_window;
    tilanux::ui::Label* m_title;
    tilanux::ui::HeaderButtonGroup* m_sidebarGroup;
    tilanux::ui::HeaderButton* m_sidebarButton;
    tilanux::ui::SegmentedControl* m_viewSwitch;
    tilanux::ui::SearchField* m_search;
    std::vector<tilanux::base::Subscription> m_subscriptions;
};

// The period's title with the previous, today and next buttons.
class NavigationRow : public tilanux::ui::View
{
public:
    explicit NavigationRow(CalendarWindow* window);
    ~NavigationRow() override;

    // The title can reach below the buttons.
    double rowHeight() const;

protected:
    void layout() override;

private:
    double titleTop() const;

    CalendarWindow* m_window;
    tilanux::ui::Label* m_title;
    tilanux::ui::CardButton* m_previous;
    tilanux::ui::CardButton* m_today;
    tilanux::ui::CardButton* m_next;
    std::vector<tilanux::base::Subscription> m_subscriptions;
};
