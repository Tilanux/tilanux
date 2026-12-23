// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Page.h"
#include "ui/DialogWindow.h"

namespace tilanux::ui {
class ScrollView;
class WindowHeader;
}

class InstallerFrame : public tilanux::ui::View
{
public:
    InstallerFrame();
    // The header only offers closing: the installer is never an ordinary
    // desktop window.
    void setHeader(bool visible);
    void resetScroll();
    bool acceptsPointer() const override { return true; }

    tilanux::ui::View* pages;
    tilanux::ui::DialogButton* other;
    tilanux::ui::DialogButton* back;
    tilanux::ui::DialogButton* primary;
    std::function<void()> onContinue;

protected:
    bool keyPress(const tilanux::ui::KeyEvent& event) override;
    void pointerPress(const tilanux::ui::PointerEvent& event) override;
    void layout() override;

private:
    tilanux::ui::WindowHeader* m_header;
    tilanux::ui::Label* m_title;
    tilanux::ui::ScrollView* m_viewport;
};
