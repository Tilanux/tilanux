// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/AssistantMetrics.h"
#include "ui/Image.h"
#include "ui/Label.h"
#include "ui/ListView.h"
#include "ui/View.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace tilanux::ui {

class Icon;
class ThemeIcon;

namespace assistant {

Label* addLabel(View* parent, std::string text, double size = 0, int weight = 400);

// The fill of cards and fields on the window's second background.
Color cardColor();

} // namespace assistant

// A raster picture, decoded once when it is created and drawn to fit the
// view, its shape kept.
class AssistantPicture : public View
{
public:
    explicit AssistantPicture(std::string path = {});

protected:
    void paint(Painter& painter) override;

private:
    Image m_image;
};

// A plate of assistant::cardColor() on the window, the rows of a list or a
// form on it.
class AssistantCard : public View
{
public:
    // Lines between rows of this height, from the rows' text edge.
    void setRowSeparators(double rowHeight);

protected:
    void paint(Painter& painter) override;

private:
    double m_rowHeight = 0;
};

// A row of a card to choose: an icon and a title over a detail, with a check
// mark at its end on the one chosen. It reaches the card's edges, and a line
// parts it from the row under it.
class ChoiceRow : public View
{
public:
    ChoiceRow();
    AccessibleRole accessibleRole() const override { return AccessibleRole::ListItem; }
    bool accessibleSelected() const override { return m_selected; }
    std::string accessibleName() const override { return m_title->text(); }

    void setIconName(const std::string& name);
    void setTitle(std::string title);
    void setDetail(std::string detail);
    void setSelected(bool selected);
    bool isSelected() const { return m_selected; }
    void setSeparatorVisible(bool visible);
    // The card it lies on, whose corners its pressed background keeps to.
    void setCard(const View* card);

    // With a title alone, and with a detail under it.
    static constexpr double kHeight = 44;
    static constexpr double kTallHeight = 60;

    bool acceptsPointer() const override { return isEnabled(); }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void enabledChanged() override;
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;

private:
    double textLeft() const;

    ThemeIcon* m_icon;
    Label* m_title;
    Label* m_detail;
    Icon* m_check;
    const View* m_card = nullptr;
    bool m_selected = false;
    bool m_separator = true;
    bool m_pressed = false;
};

// An account picture, cut to a circle. With onClicked it is a button.
class AccountPicture : public View
{
public:
    explicit AccountPicture(const std::string& file = {});

    void setFile(const std::string& file);
    const std::string& file() const { return m_file; }
    // A ring of the highlight around it, for the one chosen among several.
    void setSelected(bool selected);

    bool acceptsPointer() const override { return bool(onClicked); }
    bool acceptsFocus() const override { return bool(onClicked); }
    AccessibleRole accessibleRole() const override { return onClicked ? AccessibleRole::Button : AccessibleRole::Group; }
    bool accessibleSelected() const override { return m_selected; }

    std::function<void()> onClicked;

protected:
    bool keyPress(const KeyEvent& event) override;
    void focusIn(FocusReason) override { requestPaint(); }
    void focusOut() override { requestPaint(); }
    void paint(Painter& painter) override;
    void hoverChanged() override;
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;

private:
    std::string m_file;
    Image m_image;
    bool m_selected = false;
    bool m_pressed = false;
};

// A row of the summary: a picture, a title and a line under it. Text too
// long for one line wraps, and the row grows by its lines.
class SummaryItem : public View
{
public:
    SummaryItem();

    void setPicture(std::unique_ptr<View> picture);
    void setText(std::string title, std::string detail);
    void setSeparatorVisible(bool visible);
    double heightForWidth(double width) const override;

    // With a title and a detail of one line each.
    static constexpr double kHeight = 60;
    static constexpr double kPictureSize = 36;

protected:
    void layout() override;
    void paint(Painter& painter) override;

private:
    double textHeight(double width) const;

    View* m_picture = nullptr;
    Label* m_title;
    Label* m_detail;
    bool m_separator = true;
};

// A line under a card that must not be missed: on a tint of red, a warning
// sign before it. Not a warning, it is a plain centred line.
class Callout : public View
{
public:
    Callout();

    void setText(std::string text, bool warning);
    double heightForWidth(double width) const override;

protected:
    void layout() override;
    void paint(Painter& painter) override;

private:
    Icon* m_sign;
    Label* m_text;
    bool m_warning = true;
};

// ScrollView clamps against the laid-out content, which a replacement list
// does not have until its first layout.
class ChoiceList final : public ListView
{
public:
    void restoreScroll(PointF offset);
    void reveal(size_t row);

protected:
    void layout() override;

private:
    std::optional<PointF> m_offset;
    std::optional<size_t> m_reveal;
};

// A card's list of ChoiceRows, each rowHeight tall.
ChoiceList* addChoiceList(AssistantCard* card, double rowHeight);

} // namespace tilanux::ui
