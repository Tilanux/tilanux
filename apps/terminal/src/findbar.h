// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: MIT

#pragma once

#include <functional>
#include <string>

#include "base/signal.h"
#include "ui/view.h"

namespace term {
class TerminalView;
}

namespace titanium::ui {
class HeaderButton;
}

class FindField;

// Floats over a terminal while searching its output and history. Enter goes to
// the next older match, Shift+Enter to the next newer one. Drawn in the
// terminal's colours; the field itself has no frame, only the bar does.
class FindBar : public titanium::ui::View
{
public:
    explicit FindBar(term::TerminalView* terminal);
    ~FindBar() override;

    // The colour scheme's own colours.
    void setColors(titanium::ui::Color background, titanium::ui::Color text, bool darkMode,
                   titanium::ui::Color error, titanium::ui::Color accent);

    void open(const std::string& text);
    void close();
    void retranslate();

    std::function<void()> onClosed;

    titanium::ui::SizeF sizeHint() const override { return {320, 40}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(titanium::ui::Painter& painter) override;

private:
    void search(bool forwards, bool fromSelection);
    void updateColors();

    term::TerminalView* m_terminal;
    FindField* m_field;
    titanium::ui::HeaderButton* m_previous;
    titanium::ui::HeaderButton* m_next;
    titanium::ui::HeaderButton* m_close;
    titanium::base::Subscription m_findResult;
    bool m_notFound = false;
    titanium::ui::Color m_background = titanium::ui::Color::rgb(0x1A1B26);
    titanium::ui::Color m_text = titanium::ui::Color::rgb(0xC0CAF5);
    titanium::ui::Color m_error = titanium::ui::Color::rgb(0xF7768E);
    titanium::ui::Color m_accent = titanium::ui::Color::rgb(0x7AA2F7);
    bool m_darkMode = true;
};
