// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "contracts/PartitionPlan.h"
#include "ui/AssistantPage.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::ui {
class BusyIndicator;
class AlertDialog;
class DialogButton;
class DialogWindow;
class Window;
}

class PartitionBar;

// Where the table's columns start, and the format column's width.
struct PartitionColumns
{
    double fileSystem = 0;
    double use = 0;
    double format = 0;
    double formatWidth = 0;

    PartitionColumns forWidth(double width) const;
};

// The disk's partitions as they will be, edited by hand: a new partition
// table, partitions added in free space or deleted, and what each is used for.
class PartitionPage : public tilanux::ui::AssistantPage
{
public:
    // One row: a planned partition or free space.
    struct Entry
    {
        // Into the plan's partitions; -1 for free space.
        int partition = -1;
        uint64_t start = 0;
        uint64_t size = 0;
    };

    explicit PartitionPage(bool uefi);
    ~PartitionPage() override;

    void discardDraft();
    bool loading() const { return m_loading; }
    void setLoading(const std::string& diskName);
    void setLayout(installer::DiskLayout layout, std::vector<std::string> fileSystems);
    void setError(const std::string& error);
    // The plan of a page made in another language; this one already loading
    // the same disk.
    void takeStateFrom(const PartitionPage& other);

    const installer::PartitionPlan& plan() const { return m_plan; }
    // As if edited into this, for tests.
    void setPlanForCapture(installer::PartitionPlan plan);
    // For tests: the dialog Add…, Edit… or New Partition Table opens, open.
    tilanux::ui::Window* openAddDialogForCapture();
    tilanux::ui::Window* openEditDialogForCapture();
    tilanux::ui::Window* openNewTableDialogForCapture();
    bool isComplete() const;
    void focusList();

    // The dialogs open over this window.
    void setWindow(tilanux::ui::Window* window) { m_window = window; }

    std::function<void()> onChanged;

    // For the views.
    const std::vector<Entry>& entries() const { return m_entries; }
    int selected() const { return m_selected; }
    void select(int row);

    double contentWidth() const override;
    double minimumContentWidth() const override;
    double contentHeight(double) const override;

protected:
    void layoutContent() override;

private:
    void changed();
    void updateActions();
    void newTable();
    void addPartition();
    void editPartition();
    void deletePartition();

    bool m_uefi;
    PartitionColumns m_columns;
    installer::PartitionPlan m_plan;
    std::vector<std::string> m_fileSystems;
    std::vector<Entry> m_entries;
    int m_selected = -1;
    bool m_loading = true;
    std::string m_error;
    const Entry* selectedEntry() const;
    tilanux::ui::Window* m_window = nullptr;
    std::unique_ptr<tilanux::ui::DialogWindow> m_dialog;
    std::unique_ptr<tilanux::ui::AlertDialog> m_confirm;

    PartitionBar* m_bar;
    tilanux::ui::AssistantCard* m_card;
    tilanux::ui::ChoiceList* m_list;
    tilanux::ui::BusyIndicator* m_busy;
    tilanux::ui::DialogButton* m_newTable;
    tilanux::ui::DialogButton* m_add;
    tilanux::ui::DialogButton* m_edit;
    tilanux::ui::DialogButton* m_delete;
    std::vector<tilanux::ui::Label*> m_headers;
    tilanux::ui::Label* m_message;
};

// What a mount point is shown as: "/ (system)", "Swap".
std::string mountPointName(const std::string& mountPoint);
