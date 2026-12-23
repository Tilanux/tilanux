// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "ui/ScrollView.h"

namespace tilanux::ui {

class Icon;
class Label;

class ColumnHeader : public View
{
public:
    enum class Style { Compact, Resizable };
    ColumnHeader(std::string column, std::string title, bool numeric, Style style = Style::Compact);
    const std::string& column() const { return m_column; }
    void setTitle(std::string title);
    void setIndicator(bool visible, bool ascending);
    // Resizable strips arbitrate clicks and divider drags in the parent.
    bool acceptsPointer() const override { return m_style != Style::Resizable; }
    bool acceptsFocus() const override { return true; }
    AccessibleRole accessibleRole() const override { return AccessibleRole::Button; }
    std::string accessibleName() const override;
    bool accessibleSelected() const override { return m_sorted; }
    std::function<void()> onClicked;

protected:
    void paint(Painter& painter) override;
    void layout() override;
    bool keyPress(const KeyEvent& event) override;
    bool keyRelease(const KeyEvent& event) override;
    void focusOut() override { m_pressed = false; }
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;

private:
    std::string m_column;
    bool m_numeric;
    Style m_style;
    Label* m_label;
    Icon* m_indicator;
    bool m_sorted = false;
    bool m_pressed = false;
};

// A scrolling list of rows of one height. Only the rows in sight have views:
// they are made by createItem, filled by bindItem, and reused for other rows
// as the list scrolls.
class ListView : public ScrollView
{
public:
    AccessibleRole accessibleRole() const override { return AccessibleRole::List; }
    // The model resolves its stable identity to a row after sorting or filtering.
    std::function<std::optional<size_t>()> selectedRow;
    std::function<void(size_t)> onSelect;
    std::function<void()> onOpen;
    std::function<void()> onDelete;
    bool acceptsFocus() const override { return bool(onSelect) || bool(onOpen) || bool(onDelete); }

    ListView();
    ~ListView() override;

    std::function<std::unique_ptr<View>()> createItem;
    std::function<void(View* item, size_t row)> bindItem;

    void setRowCount(size_t count);
    size_t rowCount() const { return m_rowCount; }
    // Keeps the row at the top where it is.
    void setRowHeight(double height);
    double rowHeight() const { return m_rowHeight; }
    void setSpacing(double spacing);
    // Around the rows, inside the scrolled content.
    void setMargins(const Margins& margins);

    // Binds the rows in sight again, after their data changed.
    void reload();
    // The view showing the row, while it is in sight.
    View* itemForRow(size_t row) const;
    RectF rowRect(size_t row) const;
    void scrollToRow(size_t row);

protected:
    bool keyPress(const KeyEvent& event) override;
    void positionChanged() override;

private:
    class Rows;

    void updateItems(bool rebind);

    Rows* m_rows;
    size_t m_rowCount = 0;
    double m_rowHeight = 32;
    double m_spacing = 0;
    Margins m_margins;
    std::unordered_map<size_t, View*> m_items;
    std::vector<View*> m_spare;
};

} // namespace tilanux::ui
