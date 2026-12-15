// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/ListView.h"

#include "ui/CellLayout.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

namespace tilanux::ui {

ColumnHeader::ColumnHeader(std::string column, std::string title, bool numeric, Style style)
    : m_column(std::move(column))
    , m_numeric(numeric)
    , m_style(style)
    , m_label(addChild<Label>(std::move(title)))
    , m_indicator(addChild<Icon>("chevron-down", style == Style::Compact ? 10 : 12))
{
    m_label->setElide(Label::Elide::Right);
    m_indicator->setVisible(false);
}

std::string ColumnHeader::accessibleName() const
{
    return m_label->text();
}

void ColumnHeader::setTitle(std::string title)
{
    m_label->setText(std::move(title));
}

void ColumnHeader::setIndicator(bool visible, bool ascending)
{
    m_sorted = visible;
    m_indicator->setVisible(visible);
    m_indicator->setIconName(ascending ? "chevron-up" : "chevron-down");
}

void ColumnHeader::paint(Painter& painter)
{
    if (hasVisibleFocus())
        painter.fillRoundedRect(localRect(), 4, Theme::current().highlight.withAlpha(0.18));
}

bool ColumnHeader::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier || event.key != key::Space)
        return false;
    m_pressed = true;
    return true;
}

bool ColumnHeader::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || !std::exchange(m_pressed, false))
        return false;
    if (onClicked)
        onClicked();
    return true;
}

void ColumnHeader::pointerPress(const PointerEvent& event)
{
    m_pressed = event.button == MouseButton::Left;
}

void ColumnHeader::pointerRelease(const PointerEvent& event)
{
    if (std::exchange(m_pressed, false) && localRect().contains(event.position) && onClicked)
        onClicked();
}

void ColumnHeader::layout()
{
    const auto& theme = Theme::current();
    const bool compact = m_style == Style::Compact;
    const Color ink = !compact && m_sorted ? theme.text : theme.disabledText;
    m_label->setColor(ink);
    m_label->setWeight(compact ? 500 : (m_sorted ? 600 : 400));
    m_label->setFontSize(compact ? 12 : std::round(theme.fontPointSize * 92) / 100 * 4 / 3);
    const auto size = m_label->sizeHint();
    const double glyph = compact ? 10 : 12;
    const double gap = compact ? 2 : 4;
    const double inset = compact ? (m_numeric ? 4 : 12) : 0;
    const double end = compact || m_sorted ? glyph + gap : 0;
    const double width = std::min(size.width, std::max(0.0, geometry().width - inset - end));
    const double x = m_numeric ? std::max(0.0, geometry().width - width - end) : inset;
    m_label->setGeometry({x, rounding::centeredStart(geometry().height, size.height), width, size.height});
    m_indicator->setColor(ink);
    m_indicator->setGeometry({x + width + gap, rounding::centeredStart(geometry().height, glyph), glyph, glyph});
}

bool ListView::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier || !m_rowCount)
        return ScrollView::keyPress(event);
    if (onSelect && (event.key == key::Up || event.key == key::Down
                     || event.key == key::Home || event.key == key::End)) {
        const auto current = selectedRow ? selectedRow() : std::nullopt;
        size_t row = 0;
        if (event.key == key::End)
            row = m_rowCount - 1;
        else if (current && *current < m_rowCount) {
            if (event.key == key::Up)
                row = *current ? *current - 1 : 0;
            if (event.key == key::Down)
                row = std::min(*current + 1, m_rowCount - 1);
        }
        scrollToRow(row);
        onSelect(row);
        return true;
    }
    if (event.key == key::Return && onOpen) {
        onOpen();
        return true;
    }
    if (event.key == key::Delete && onDelete) {
        onDelete();
        return true;
    }
    return ScrollView::keyPress(event);
}

// The scrolled content: as tall as all rows, holding only those in sight.
class ListView::Rows : public View
{
public:
    explicit Rows(ListView* list)
        : m_list(list)
    {
    }

    SizeF sizeHint() const override { return {0, heightForWidth(0)}; }

    double heightForWidth(double) const override
    {
        const ListView* list = m_list;
        const double rows = double(list->m_rowCount);
        const double spacing = list->m_rowCount > 1 ? list->m_spacing * (rows - 1) : 0;
        return list->m_margins.vertical() + rows * list->m_rowHeight + spacing;
    }

protected:
    void layout() override
    {
        for (const auto& [row, item] : m_list->m_items)
            item->setGeometry(m_list->rowRect(row));
    }

private:
    ListView* m_list;
};

ListView::ListView()
    : m_rows(setContent<Rows>(this))
{
}

ListView::~ListView() = default;

void ListView::setRowCount(size_t count)
{
    m_rowCount = count;
    m_rows->requestLayout();
    updateItems(true);
}

void ListView::setRowHeight(double height)
{
    if (height == m_rowHeight)
        return;
    // The row at the top stays there, as far into it as before.
    const double pitch = m_rowHeight + m_spacing;
    const double top = pitch > 0 ? std::max(0.0, scrollPosition().y - m_margins.top) / pitch : 0;
    m_rowHeight = height;
    m_rows->requestLayout();
    // The content's new height, before the position is set within it.
    ScrollView::layout();
    if (top > 0)
        setScrollPosition({scrollPosition().x, m_margins.top + top * (m_rowHeight + m_spacing)});
}

void ListView::setSpacing(double spacing)
{
    if (spacing == m_spacing)
        return;
    m_spacing = spacing;
    m_rows->requestLayout();
}

void ListView::setMargins(const Margins& margins)
{
    if (margins == m_margins)
        return;
    m_margins = margins;
    m_rows->requestLayout();
}

void ListView::reload()
{
    updateItems(true);
}

View* ListView::itemForRow(size_t row) const
{
    const auto it = m_items.find(row);
    return it == m_items.end() ? nullptr : it->second;
}

RectF ListView::rowRect(size_t row) const
{
    const double width = std::max(0.0, contentSize().width - m_margins.horizontal());
    return {m_margins.left, m_margins.top + double(row) * (m_rowHeight + m_spacing), width,
            m_rowHeight};
}

void ListView::scrollToRow(size_t row)
{
    if (row < m_rowCount)
        ensureVisible(rowRect(row).adjusted(0, -m_margins.top, 0, m_margins.bottom));
}

void ListView::positionChanged()
{
    updateItems(false);
}

void ListView::updateItems(bool rebind)
{
    if (!createItem)
        return;

    // The rows in sight, with the overscroll of a rubber band taken as the edge.
    const double pitch = m_rowHeight + m_spacing;
    const double top = std::max(0.0, scrollPosition().y - m_margins.top);
    const double bottom = std::max(0.0, scrollPosition().y + geometry().height - m_margins.top);
    size_t first = 0;
    size_t last = 0;
    if (m_rowCount > 0 && pitch > 0) {
        first = std::min(m_rowCount, size_t(std::floor(top / pitch)));
        last = std::min(m_rowCount, size_t(std::ceil(bottom / pitch)));
    }

    for (auto it = m_items.begin(); it != m_items.end();) {
        if (it->first < first || it->first >= last) {
            it->second->setVisible(false);
            m_spare.push_back(it->second);
            it = m_items.erase(it);
        } else {
            ++it;
        }
    }

    for (size_t row = first; row < last; ++row) {
        View* item = itemForRow(row);
        const bool fresh = !item;
        if (fresh) {
            if (!m_spare.empty()) {
                item = m_spare.back();
                m_spare.pop_back();
                item->setVisible(true);
            } else {
                std::unique_ptr<View> created = createItem();
                item = created.get();
                m_rows->addChild(std::move(created));
            }
            m_items.emplace(row, item);
            item->setGeometry(rowRect(row));
        }
        if ((fresh || rebind) && bindItem)
            bindItem(item, row);
    }
}

} // namespace tilanux::ui
