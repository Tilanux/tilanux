// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/scroll_view.h"

#include <functional>
#include <string>
#include <vector>

namespace tilanux::ui {
class DialogButton;
class Label;
class ThemeIcon;
}

// A window without a file: how to open one, and the files opened recently;
// scrolls when the window is too short for them.
class WelcomePage : public tilanux::ui::ScrollView
{
public:
    WelcomePage();

    // The recent files, newest first; five of them are listed.
    void setRecentFiles(const std::vector<std::string>& paths);
    void retranslate();

    std::function<void()> onOpen;
    std::function<void(const std::string& path)> onRecentClicked;
    std::function<void()> onClearRecent;

private:
    class Clickable;
    class Column;
    class RecentCard;
    class RecentRow;

    double stackHeight() const;
    void layoutColumn(double pageWidth, double pageHeight);

    Column* m_column;
    tilanux::ui::ThemeIcon* m_icon;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_subtitle;
    tilanux::ui::DialogButton* m_open;
    tilanux::ui::Label* m_recentLabel;
    Clickable* m_clear;
    tilanux::ui::Label* m_clearLabel;
    tilanux::ui::View* m_card;
    std::vector<RecentRow*> m_rows;
};
