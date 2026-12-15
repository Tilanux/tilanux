// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: MIT
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "base/File.h"
#include "ui/Clipboard.h"
#include "ui/Keys.h"
#include "platform/TestInput.h"
#include "platform/TestDriver.h"
#include "ui/Window.h"

#include "Session.h"
#include "TerminalPage.h"
#include "TerminalSettings.h"
#include "TerminalView.h"
#include "TerminalWindow.h"
#include "Windows.h"

// Terminal windows of one process, with settings of their own, each shown
// and worked only through a driver.
class Scenario
{
public:
    Scenario()
    {
        EXPECT_TRUE(m_directory.isValid());
    }

    TerminalSettings& settings() { return m_settings; }
    const std::string& directory() const { return m_directory.path(); }

    // /bin/sh in the scenario's directory.
    TerminalWindow::Options shell() const
    {
        TerminalWindow::Options options;
        options.startDirectory = directory();
        options.command = {"/bin/sh"};
        options.restoresSize = false;
        return options;
    }

    // A program that takes the keyboard raw, writes `output`, by default
    // asking for bracketed paste, and then writes what it receives to `path`.
    TerminalWindow::Options recorder(const std::string& path, const std::string& output = "\\033[?2004h") const
    {
        TerminalWindow::Options options = shell();
        options.command = {"/bin/sh", "-c", "stty raw -echo; printf '" + output + "'; exec cat > '" + path + "'"};
        return options;
    }

    // A new window of the process, shown, with the keyboard.
    tilanux::ui::TestDriver& open(TerminalWindow::Options options)
    {
        tilanux::ui::TestDriver& driver = attach(m_windows.create(std::move(options))->window());
        driver.setKeyboardFocus(true);
        return driver;
    }

    // The dialog the window shows, which must be there.
    tilanux::ui::TestDriver& dialog(tilanux::ui::TestDriver& driver)
    {
        tilanux::ui::Window* window = driver.dialog();
        EXPECT_NE(window, nullptr);
        return attach(window ? *window : driver.window());
    }

    void confirm(tilanux::ui::TestDriver& driver, bool destructive = false)
    {
        tilanux::ui::TestDriver& question = dialog(driver);
        ASSERT_NE(&question.window(), &driver.window());
        question.setKeyboardFocus(true);
        if (destructive)
            question.typeKey(tilanux::ui::key::Tab);
        question.typeKey(tilanux::ui::key::Return);
    }

private:
    tilanux::ui::TestDriver& attach(tilanux::ui::Window& window)
    {
        m_drivers.emplace_back(window, [](const std::string& message) { ADD_FAILURE() << message; });
        m_drivers.back().layout();
        return m_drivers.back();
    }

    tilanux::base::file::TemporaryDirectory m_directory{"/tmp", "terminal-scenario"};
    TerminalSettings m_settings{m_directory.path() + "/terminal.conf"};
    Windows m_windows{m_settings};
    std::deque<tilanux::ui::TestDriver> m_drivers;
};

// The window's tabs, in no particular order.
inline std::vector<TerminalPage*> tabs(tilanux::ui::TestDriver& driver)
{
    return driver.findAll<TerminalPage>("tab:page");
}

// The tab the window shows.
inline TerminalPage* shownTab(tilanux::ui::TestDriver& driver)
{
    for (TerminalPage* page : tabs(driver)) {
        if (page->isVisible())
            return page;
    }
    return nullptr;
}

// A command line typed into the shown tab, and Enter.
inline void run(tilanux::ui::TestDriver& driver, const std::string& command)
{
    driver.typeText(command);
    driver.typeKey(tilanux::ui::key::Return, tilanux::ui::NoModifier, "\r");
}

// Shells take longer than views to answer.
inline bool waitFor(const std::function<bool()>& condition)
{
    return tilanux::ui::TestDriver::waitFor(condition, std::chrono::seconds(5));
}

inline std::string contents(const std::string& path)
{
    return tilanux::base::file::read(path).value_or(std::string());
}

// A program that prints the text and then sits there, so nothing else lands on the screen.
inline TerminalWindow::Options printer(const Scenario& scenario, const std::string& text)
{
    TerminalWindow::Options options = scenario.shell();
    options.command = {"/bin/sh", "-c", "printf '" + text + "'; exec sleep 30"};
    return options;
}

inline bool shows(tilanux::ui::TestDriver& driver, const std::string& text)
{
    TerminalPage* page = shownTab(driver);
    if (!page)
        return false;
    term::Terminal& terminal = page->session().terminal();
    for (int line = 0; line < terminal.lines(); ++line) {
        if (terminal.logicalLine(line).text.find(text) != std::string::npos)
            return true;
    }
    return false;
}

inline std::string selection(tilanux::ui::TestDriver& driver)
{
    return shownTab(driver)->terminal()->selectedText();
}

// The viewport cell where the text starts, in (column, line); (-1, -1) when
// it shows nowhere.
inline std::pair<int, int> cellOf(tilanux::ui::TestDriver& driver, const std::string& text)
{
    term::Terminal& terminal = shownTab(driver)->session().terminal();
    for (int line = 0; line < terminal.lines(); ++line) {
        const term::Terminal::LogicalLine logical = terminal.logicalLine(line);
        const size_t at = logical.text.find(text);
        if (at != std::string::npos)
            return {logical.cells[at].second, logical.cells[at].first};
    }
    return {-1, -1};
}

// The middle of a viewport cell, in the window's coordinates.
inline tilanux::ui::PointF cellCentre(tilanux::ui::TestDriver& driver, std::pair<int, int> cell)
{
    term::TerminalView* view = shownTab(driver)->terminal();
    const term::CellMetrics& metrics = view->cellMetrics();
    const double scale = driver.window().scale();
    const double margin = std::lround(scale);
    return view->mapToWindow({(margin + (cell.first + 0.5) * metrics.width) / scale,
                              (margin + (cell.second + 0.5) * metrics.height) / scale});
}

// Pressed as many times as the count, released but for the last when held.
inline void clickAt(tilanux::ui::TestDriver& driver, tilanux::ui::PointF point, int count, bool hold = false)
{
    tilanux::ui::TestInput::movePointer(driver.window(), point);
    for (int i = 0; i < count; ++i) {
        tilanux::ui::TestInput::press(driver.window(), point);
        if (!hold || i + 1 < count)
            tilanux::ui::TestInput::release(driver.window(), point);
    }
}

inline std::string primarySelection()
{
    std::string text;
    tilanux::ui::Clipboard::requestText([&](std::string received) { text = std::move(received); },
                                         tilanux::ui::ClipboardMode::Selection);
    return text;
}

inline std::string copied(tilanux::ui::TestDriver& driver)
{
    driver.chooseMenuItem("Edit", "Copy");
    std::string text;
    tilanux::ui::Clipboard::requestText([&](std::string received) { text = std::move(received); });
    return text;
}
