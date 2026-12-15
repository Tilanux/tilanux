// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/signal.h"
#include "ui/list_view.h"
#include "ui/view.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Monitor;
class Plate;
class ProcessList;
namespace tilanux::resources { struct ProcessRecord; }

namespace tilanux::ui {
class Icon;
class Button;
class WindowHeader;
class Label;
class SearchField;
class SegmentedControl;
} // namespace tilanux::ui

// The process the window acts on: its PID and start time, as the list it was
// picked from names it.
struct Selection
{
    int pid = 0;
    uint64_t startTicks = 0;
    bool application = true;
};

// The process list's rows; Up and Down move the selection, Return opens it
// and Delete asks to quit it.
class ProcessListView : public tilanux::ui::ListView
{
public:
    bool acceptsFocus() const override { return true; }

    std::function<void(int step)> onStep;
    std::function<void()> onOpen;
    std::function<void()> onQuit;

protected:
    bool keyPress(const tilanux::ui::KeyEvent& event) override;
};

class ProcessesPage : public tilanux::ui::View
{
public:
    ProcessesPage(Monitor& monitor, Selection& selection);

    void setResource(int index);
    std::function<void(int)> onResourceChanged;
    bool applicationsMode() const;
    ProcessList& list() const;
    bool isEditingSearch() const;
    void focusSearch();
    void clearSearch();
    // After the selection changed elsewhere.
    void selectionChanged();
    // Where the list's scroll bar goes, at the window's edge.
    ProcessListView* listView() const { return m_list; }

    std::function<void()> onSelectionChanged;
    std::function<void()> onOpenDetails;
    std::function<void(bool force)> onConfirmEnd;
    std::function<void(tilanux::ui::PointF position)> onContextMenu;

protected:
    void layout() override;

private:
    class QuitButton;
    class ColumnHeader;
    class Row;

    void select(size_t row);
    void clearSelection();
    void reload();
    void updateSorting();
    double nameWidth() const;

    Monitor& m_monitor;
    Selection& m_selection;
    tilanux::ui::WindowHeader* m_header;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_subtitle;
    tilanux::ui::Button* m_inspect;
    tilanux::ui::SegmentedControl* m_resources;
    int m_resource = -1;
    tilanux::ui::SearchField* m_search;
    QuitButton* m_quit;
    Plate* m_table;
    std::vector<ColumnHeader*> m_headers;
    View* m_hairline;
    ProcessListView* m_list;
    View* m_empty;
    tilanux::ui::Label* m_emptyTitle;
    tilanux::ui::Label* m_emptyText;
    std::vector<tilanux::base::Subscription> m_subscriptions;
};
