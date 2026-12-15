// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef PAGEBARS_H
#define PAGEBARS_H


#include "base/Signal.h"
#include "base/Timer.h"
#include "ui/FloatingCard.h"
#include "ui/Button.h"
#include "ui/View.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace tilanux::ui {
class Label;
class Menu;
class ProgressBar;
}

class Document;
class EditorPage;

// One line under the text: where the cursor is, and the document's
// indentation, language, line endings and encoding, each a menu to change it.
class StatusBar : public tilanux::ui::View
{
public:
    explicit StatusBar(EditorPage &page);
    ~StatusBar() override;

    // The document or the view changed what the bar shows.
    void update();
    void openEncodingMenu(tilanux::ui::PointF windowPosition);

    tilanux::ui::SizeF sizeHint() const override { return {0, 28}; }

protected:
    void layout() override;
    void paint(tilanux::ui::Painter &painter) override;

private:
    tilanux::ui::CardButton *addItem(const std::string &name);
    void openIndentMenu(tilanux::ui::PointF position);
    void openLanguageMenu(tilanux::ui::PointF position);
    void openLineEndingMenu(tilanux::ui::PointF position);

    EditorPage &m_page;
    tilanux::ui::CardButton *m_position;
    tilanux::ui::CardButton *m_zoom;
    tilanux::ui::CardButton *m_readOnly;
    tilanux::ui::CardButton *m_indentation;
    tilanux::ui::CardButton *m_language;
    tilanux::ui::CardButton *m_lineEnding;
    tilanux::ui::CardButton *m_encoding;
    std::vector<tilanux::ui::CardButton *> m_items;
    std::unique_ptr<tilanux::ui::Menu> m_menu;
};

// A problem with the document, shown above its text with what can be done
// about it: changed or deleted on disk, unreadable characters, permissions.
class InfoBar : public tilanux::ui::View
{
public:
    explicit InfoBar(EditorPage &page);

    void update();
    const std::string &message() const { return m_message; }

    double heightForWidth(double width) const override;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter &painter) override;

private:
    bool warning() const;

    EditorPage &m_page;
    tilanux::ui::Label *m_label;
    std::vector<tilanux::ui::Button *> m_buttons;
    std::vector<std::function<void()>> m_actions;
    std::string m_message;
    int m_notice = 0;
};

// Find, and with the disclosure open, replace: a card floating over the top
// right of the text, which stays where it is. Matches are found while typing;
// the options sit inside the field.
class FindBar : public tilanux::ui::FloatingCard
{
public:
    explicit FindBar(EditorPage &page);
    ~FindBar() override;

    void open(const std::string &text, bool replace);
    void close(bool focusEditor = true);
    void find(bool backwards);
    // The search follows the field and the options.
    void update();
    void refresh();
    void retranslate();
    bool replacing() const { return m_replacing; }

    double implicitHeight() const;

protected:
    void layout() override;

private:
    tilanux::ui::CardButton *addToggle(const std::string &label);
    void setTexts();
    void setReplacing(bool replacing);

    EditorPage &m_page;
    bool m_replacing = false;
    bool m_inSelection = false;
    tilanux::ui::CardButton *m_disclosure;
    tilanux::ui::CardField *m_field;
    tilanux::ui::Label *m_count;
    tilanux::ui::CardButton *m_caseToggle;
    tilanux::ui::CardButton *m_wordsToggle;
    tilanux::ui::CardButton *m_regexToggle;
    tilanux::ui::CardButton *m_selectionToggle;
    tilanux::ui::CardButton *m_previous;
    tilanux::ui::CardButton *m_next;
    tilanux::ui::CardButton *m_close;
    tilanux::ui::CardField *m_replaceField;
    tilanux::ui::Button *m_replace;
    tilanux::ui::Button *m_replaceAll;
    tilanux::base::Timer m_wrapped;
};

// "Line" or "line:column" in a small card where the find card floats; Enter
// jumps, Escape goes back to the text.
class GoToLineBar : public tilanux::ui::FloatingCard
{
public:
    explicit GoToLineBar(EditorPage &page);

    void open();
    void close();
    void accept();
    void refresh();

    static constexpr double implicitWidth = 300;
    double implicitHeight() const { return 32 + padding * 2; }

protected:
    void layout() override;

private:
    bool target(int *line, int *column) const;
    bool valid() const;

    EditorPage &m_page;
    tilanux::ui::CardField *m_field;
    tilanux::ui::CardButton *m_close;
};

// "Opening …", its progress and Cancel, over the editor while a file loads.
class LoadingView : public tilanux::ui::View
{
public:
    explicit LoadingView(EditorPage &page);

    void update();
    void retranslate();

protected:
    void layout() override;

private:
    EditorPage &m_page;
    tilanux::ui::Label *m_label;
    tilanux::ui::ProgressBar *m_progress;
    tilanux::ui::Button *m_cancel;
};

#endif
