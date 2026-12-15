// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "ui/Layout.h"
#include "ui/CellLayout.h"

namespace tilanux::ui {
class Animation;
class Icon;
class Label;
class ListView;
class Switch;
class TextField;
}

namespace settings {

// A view at the end of a row whose box reaches past the row's content edge,
// so its drawing, not its box, ends where a switch does.
class TrailingOverhang
{
public:
    virtual ~TrailingOverhang() = default;
    virtual double trailingOverhang() const = 0;
};

// One row of a list card. The press background fills the whole row and only
// rounds the corners it shares with the card, which the row finds out from
// its visible sibling rows; a separator runs between rows. Content goes into
// the row after the label, a leading view before it, and details unfold
// below the row while it is expanded.
class ListRow : public tilanux::ui::View
{
public:
    explicit ListRow(std::string text = {});
    ~ListRow() override;

    AccessibleRole accessibleRole() const override { return m_interactive ? AccessibleRole::Button : AccessibleRole::Group; }
    std::string accessibleName() const override { return m_text; }
    void setText(std::string text);
    const std::string& text() const { return m_text; }

    template<typename T, typename... Args>
    T* addContent(Args&&... args)
    {
        return m_row->addChild<T>(std::forward<Args>(args)...);
    }
    tilanux::ui::RowLayout* contentRow() const { return m_row; }
    void setContentSpacing(double spacing);

    // Goes before the label: an icon, a colour swatch.
    template<typename T, typename... Args>
    T* setLeading(Args&&... args)
    {
        auto view = std::make_unique<T>(std::forward<Args>(args)...);
        T* leading = view.get();
        setLeadingView(std::move(view));
        return leading;
    }
    void setLeadingView(std::unique_ptr<tilanux::ui::View> view);

    // A panel that unfolds below the row while the row is expanded.
    tilanux::ui::ColumnLayout* details();
    void setExpanded(bool expanded);
    bool isExpanded() const { return m_expanded; }

    // A row that only holds a control, such as a switch, neither highlights
    // nor reacts to clicks.
    void setInteractive(bool interactive);
    bool isInteractive() const { return m_interactive; }
    // Off for a row whose actions are buttons inside it.
    void setHighlightOnPress(bool highlight) { m_highlightOnPress = highlight; }
    void setSeparatorVisible(bool visible);
    // Something other than list rows sits above this row in the card, so the
    // row does not share the card's top corners.
    void setContentAbove(bool contentAbove);
    void setMinimumRowHeight(double height);
    // Lifts the label by half this, onto a control with captions hanging below it.
    void setLabelBottomMargin(double margin);

    // For a row a ListView made: the view reuses rows, so they are not
    // siblings in row order, and the row's neighbours come from the view.
    // Call from bindItem with the row's index; a null view drops it.
    void setViewIndex(tilanux::ui::ListView* view, int index);

    bool isHighlighted() const;
    // The row itself, without its details.
    double rowHeight() const;

    tilanux::ui::SizeF sizeHint() const override;
    double heightForWidth(double width) const override;
    bool acceptsPointer() const override { return m_interactive; }
    bool acceptsFocus() const override { return m_interactive; }

    std::function<void()> onClicked;
    // isHovered() changed: the pointer is over the row, whatever is under it
    // inside the row, as a HoverHandler on it has it.
    std::function<void()> onHoveredChanged;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;
    void enabledChanged() override;
    void hoverChanged() override;
    void pointerPress(const tilanux::ui::PointerEvent& event) override;
    void pointerRelease(const tilanux::ui::PointerEvent& event) override;
    bool keyPress(const tilanux::ui::KeyEvent& event) override;

    tilanux::ui::Label* label() const { return m_label; }

private:
    // The visible list rows among the parent's children, around this one.
    struct Neighbours
    {
        bool first = true;
        bool last = true;
        ListRow* previous = nullptr;
        ListRow* next = nullptr;
    };
    Neighbours neighbours() const;
    double rowHeightForWidth(double width) const;
    double detailsHeight(double width) const;
    void setPressed(bool pressed);

    void updateLabelHints();

protected:
    tilanux::ui::View* m_labelledControl = nullptr;

private:

    std::string m_text;
    tilanux::ui::RowLayout* m_row;
    // QML's Row of leading items, shown while it holds one.
    tilanux::ui::Row* m_leadingBox;
    tilanux::ui::View* m_leading = nullptr;
    tilanux::ui::Label* m_label;
    tilanux::ui::View* m_detailsClip = nullptr;
    tilanux::ui::ColumnLayout* m_details = nullptr;
    std::unique_ptr<tilanux::ui::Animation> m_detailsAnimation;
    // 0 folded, 1 unfolded; animated between.
    double m_unfolded = 0;
    double m_unfoldedFrom = 0;
    bool m_expanded = false;
    bool m_interactive = true;
    bool m_highlightOnPress = true;
    bool m_separatorVisible = true;
    bool m_contentAbove = false;
    bool m_pressed = false;
    double m_minimumRowHeight;
    double m_labelBottomMargin = 0;
    tilanux::ui::ListView* m_view = nullptr;
    int m_viewIndex = -1;
};

// FishUI's switch with `rightPadding: 0` at the end of a row: its 8 px left
// padding, then the indicator flush with the content edge.
void setTrailingSwitchPadding(tilanux::ui::Switch* toggle);

// A row holding only a switch at its end, flush with the content edge; the
// row itself does not react to clicks.
class SwitchRow : public ListRow
{
public:
    explicit SwitchRow(std::string text = {});

    tilanux::ui::Switch* control() const { return m_switch; }
    void setChecked(bool checked);
    bool isChecked() const;

    // After the user flipped the switch.
    std::function<void(bool checked)> onToggled;

private:
    tilanux::ui::Switch* m_switch;
};

// A row whose value is typed into it: the label, then a text field of the
// given width without a frame, the card being one, its text against the
// row's end as a value's is. A press anywhere in the row goes to the field.
class TextFieldRow : public ListRow
{
public:
    TextFieldRow(std::string text, double fieldWidth);

    tilanux::ui::TextField* field() const { return m_field; }
    void setFieldWidth(double width);

    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const tilanux::ui::PointerEvent& event) override;
    void pointerRelease(const tilanux::ui::PointerEvent& event) override;

private:
    tilanux::ui::TextField* m_field;
};

// A read-only row: the label, then its value in secondary text. Hidden while
// there is no value.
class InfoRow : public ListRow
{
public:
    explicit InfoRow(std::string text = {}, std::string value = {});

    void setValue(std::string value);

protected:
    void layout() override;

private:
    tilanux::ui::Label* m_value;
};

// One of FishUI's glyphs at the end of a row.
class TrailingIcon : public tilanux::ui::View, public TrailingOverhang
{
public:
    explicit TrailingIcon(std::string name, double size = 16);

    tilanux::ui::Icon* icon() const { return m_icon; }

    tilanux::ui::SizeF sizeHint() const override { return {m_size, m_size}; }
    double trailingOverhang() const override { return m_overhang; }

protected:
    void layout() override;

private:
    tilanux::ui::Icon* m_icon;
    double m_size;
    double m_overhang;
};

// A row that leads to another page.
class NavigationItem : public ListRow
{
public:
    explicit NavigationItem(std::string text = {});

    // The current choice, shown before the chevron.
    void setValue(std::string value);

protected:
    void layout() override;

private:
    tilanux::ui::Label* m_value;
};

} // namespace settings
