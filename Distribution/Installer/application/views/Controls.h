// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/Image.h"
#include "ui/Label.h"
#include "ui/ListView.h"
#include "ui/View.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::ui {
class Icon;
class ThemeIcon;
}

// The width of every page's text and content.
inline constexpr double kContentWidth = 480;
// Preferred initial size in logical pixels.
inline constexpr double kWindowWidth = 820;
inline constexpr double kWindowHeight = 580;
// From the window's edges to its buttons and to a page's icon.
inline constexpr double kWindowMargin = 32;
// The window's buttons, kWindowMargin from its bottom.
inline constexpr double kButtonHeight = 36;
// The icon above a page's title.
inline constexpr double kIconSize = 64;
// The radius of the cards, and the gap a row's background keeps to them.
inline constexpr double kCardRadius = 12;
inline constexpr double kCardInset = 4;
// From a card's edges to the text and pictures on it.
inline constexpr double kCardPadding = 20;

// The path of one of the installer's own files, such as
// "tilanux-installer-autostart.desktop".
std::string dataPath(const std::string& name);
void setDataDirectory(std::string directory);

// The Tilanux wordmark, the OS identity every program shares; packaged by
// tilanux-release at /usr/share/tilanux/wordmark.png.
std::string wordmarkPath();

// The account pictures the system comes with, by path and in order.
std::vector<std::string> accountPictures();
// The path of the one named, as Options::picture names it.
std::string accountPicturePath(const std::string& name);

tilanux::ui::Label* addLabel(tilanux::ui::View* parent, std::string text, double size = 0, int weight = 400);

// The fill of cards and fields on the window's second background.
tilanux::ui::Color cardColor();

// A raster picture, decoded once when it is created and drawn to fit the
// view, its shape kept.
class Picture : public tilanux::ui::View
{
public:
    explicit Picture(std::string path = {});

protected:
    void paint(tilanux::ui::Painter& painter) override;

private:
    tilanux::ui::Image m_image;
};

// A plate of cardColor() on the window, the rows of a list or a form on it.
class Card : public tilanux::ui::View
{
public:
    // Lines between rows of this height, from the rows' text edge.
    void setRowSeparators(double rowHeight);

protected:
    void paint(tilanux::ui::Painter& painter) override;

private:
    double m_rowHeight = 0;
};

// A row of a card to choose: an icon and a title over a detail, with a check
// mark at its end on the one chosen. It reaches the card's edges, and a line
// parts it from the row under it.
class ChoiceRow : public tilanux::ui::View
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
    void setCard(const tilanux::ui::View* card);

    // With a title alone, and with a detail under it.
    static constexpr double kHeight = 44;
    static constexpr double kTallHeight = 60;

    bool acceptsPointer() const override { return isEnabled(); }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;
    void enabledChanged() override;
    void pointerPress(const tilanux::ui::PointerEvent& event) override;
    void pointerRelease(const tilanux::ui::PointerEvent& event) override;

private:
    double textLeft() const;

    tilanux::ui::ThemeIcon* m_icon;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_detail;
    tilanux::ui::Icon* m_check;
    const tilanux::ui::View* m_card = nullptr;
    bool m_selected = false;
    bool m_separator = true;
    bool m_pressed = false;
};

// An account picture, cut to a circle. With onClicked it is a button.
class AccountPicture : public tilanux::ui::View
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
    bool keyPress(const tilanux::ui::KeyEvent& event) override;
    void focusIn(tilanux::ui::FocusReason) override { requestPaint(); }
    void focusOut() override { requestPaint(); }
    void paint(tilanux::ui::Painter& painter) override;
    void hoverChanged() override;
    void pointerPress(const tilanux::ui::PointerEvent& event) override;
    void pointerRelease(const tilanux::ui::PointerEvent& event) override;

private:
    std::string m_file;
    tilanux::ui::Image m_image;
    bool m_selected = false;
    bool m_pressed = false;
};

// A row of the summary: a picture, a title and a line under it. Text too
// long for one line wraps, and the row grows by its lines.
class SummaryItem : public tilanux::ui::View
{
public:
    SummaryItem();

    void setPicture(std::unique_ptr<tilanux::ui::View> picture);
    void setText(std::string title, std::string detail);
    void setSeparatorVisible(bool visible);
    double heightForWidth(double width) const override;

    // With a title and a detail of one line each.
    static constexpr double kHeight = 60;
    static constexpr double kPictureSize = 36;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    double textHeight(double width) const;

    tilanux::ui::View* m_picture = nullptr;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_detail;
    bool m_separator = true;
};

// A line under a card that must not be missed: on a tint of red, a warning
// sign before it. Not a warning, it is a plain centred line.
class Callout : public tilanux::ui::View
{
public:
    Callout();

    void setText(std::string text, bool warning);
    double heightForWidth(double width) const override;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    tilanux::ui::Icon* m_sign;
    tilanux::ui::Label* m_text;
    bool m_warning = true;
};

// "476.9 GB", in powers of ten as disks are sold; a line never breaks before
// the unit.
std::string formatSize(uint64_t bytes);

// ScrollView clamps against the laid-out content, which a replacement list
// does not have until its first layout.
class ChoiceList final : public tilanux::ui::ListView
{
public:
    void restoreScroll(tilanux::ui::PointF offset);
    void reveal(size_t row);

protected:
    void layout() override;

private:
    std::optional<tilanux::ui::PointF> m_offset;
    std::optional<size_t> m_reveal;
};

ChoiceList* addChoiceList(Card* card, double rowHeight);

struct DiskInfo;
std::string diskName(const DiskInfo& disk);
const char* diskIcon(const DiskInfo& disk);
