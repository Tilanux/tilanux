// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: MIT
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <string>

#include "base/Signal.h"
#include "ui/View.h"

namespace term {
class TerminalView;
}

namespace tilanux::ui {
class HeaderButton;
class CardField;
}

// Floats over a terminal while searching its output and history. Enter goes to
// the next older match, Shift+Enter to the next newer one. Drawn in the
// terminal's colours; the field itself has no frame, only the bar does.
class FindBar : public tilanux::ui::View
{
public:
    explicit FindBar(term::TerminalView* terminal);
    ~FindBar() override;

    // The colour scheme's own colours.
    void setColors(tilanux::ui::Color background, tilanux::ui::Color text, bool darkMode,
                   tilanux::ui::Color error, tilanux::ui::Color accent);

    void open(const std::string& text);
    void close();
    void retranslate();

    std::function<void()> onClosed;

    tilanux::ui::SizeF sizeHint() const override { return {320, 40}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    void search(bool forwards, bool fromSelection);
    void updateColors();

    term::TerminalView* m_terminal;
    tilanux::ui::CardField* m_field;
    tilanux::ui::HeaderButton* m_previous;
    tilanux::ui::HeaderButton* m_next;
    tilanux::ui::HeaderButton* m_close;
    tilanux::base::Subscription m_findResult;
    bool m_notFound = false;
    tilanux::ui::Color m_background = tilanux::ui::Color::rgb(0x1A1B26);
    tilanux::ui::Color m_text = tilanux::ui::Color::rgb(0xC0CAF5);
    tilanux::ui::Color m_error = tilanux::ui::Color::rgb(0xF7768E);
    tilanux::ui::Color m_accent = tilanux::ui::Color::rgb(0x7AA2F7);
    bool m_darkMode = true;
};
