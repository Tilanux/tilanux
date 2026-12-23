// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <string>

#include "ui/View.h"

namespace tilanux::ui {

class Label;

class Button : public View
{
public:
    enum class Style { Standard, Form, Inline, Tinted };
    explicit Button(std::string text = {}, Style style = Style::Standard);
    ~Button() override;

    AccessibleRole accessibleRole() const override { return AccessibleRole::Button; }
    std::string accessibleName() const override;
    void setText(std::string text);

    SizeF sizeHint() const override;
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override;
    void paint(Painter& painter) override;
    void enabledChanged() override;

    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;
    bool keyRelease(const KeyEvent& event) override;

private:
    Label* m_label;
    Style m_style;
    bool m_hovered = false;
    bool m_pressed = false;
};

} // namespace tilanux::ui
