// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/AssistantPage.h"
#include "ui/DialogWindow.h"

namespace tilanux::ui {

class ScrollView;
class WindowHeader;

// The centred assistant window's content: an optional header, the pages
// (AssistantPages, one shown at a time) in a scrolling viewport, and the
// navigation buttons, assistant::kWindowMargin from the bottom. Return
// activates the focused back or other button, else onContinue; Page Up and
// Page Down scroll the pages. The owner sets onContinue and the onClicked of
// every button it shows.
class AssistantFrame : public View
{
public:
    AssistantFrame();
    // The header only offers closing: an assistant is never an ordinary
    // desktop window.
    void setHeaderVisible(bool visible);
    void setTitle(std::string title);
    void resetScroll();
    bool acceptsPointer() const override { return true; }

    View* pages;
    DialogButton* other;
    DialogButton* back;
    DialogButton* primary;
    std::function<void()> onContinue;

protected:
    bool keyPress(const KeyEvent& event) override;
    void pointerPress(const PointerEvent& event) override;
    void layout() override;

private:
    WindowHeader* m_header;
    Label* m_title;
    ScrollView* m_viewport;
};

} // namespace tilanux::ui
