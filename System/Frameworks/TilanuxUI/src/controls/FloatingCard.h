// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/ActionButton.h"
#include "ui/TextField.h"

namespace tilanux::ui {

class Label;
class Icon;

class CardButton : public ActionButton
{
public:
    enum class Style { Plain, Pill };
    explicit CardButton(double size = 32, Style style = Style::Plain);
    bool accessibleSelected() const override { return m_checked; }
    std::string accessibleName() const override;

    // A glyph of the icon set, drawn at iconSize in the middle.
    void setGlyph(std::string name, double iconSize = 16);
    // A label in the middle instead of a glyph, which the button is as wide
    // as, plus `padding` on each side, unless laid out otherwise.
    Label *setLabel(std::string text, double padding = 8);
    Label *label() const { return m_label; }
    void setChecked(bool checked);

    SizeF sizeHint() const override;

protected:
    void layout() override;
    void paint(Painter &painter) override;

private:
    double iconSize() const;

    double m_size;
    double m_iconSize = -1;
    double m_padding = 8;
    Icon *m_icon = nullptr;
    Label *m_label = nullptr;
    bool m_checked = false;
    Style m_style;
};

// A text field that hands Return, Shift+Return and Escape to its owner.
class CardField : public TextField
{
public:
    std::function<void(bool shift)> onReturn;
    std::function<void()> onEscape;

protected:
    bool keyPress(const KeyEvent& event) override;
};

// A floating surface for document search and navigation.
class FloatingCard : public View
{
public:
    static constexpr double padding = 6;

    FloatingCard();

    RectF visualRect() const override;
    bool acceptsPointer() const override { return true; }

protected:
    void paint(Painter& painter) override;
};

} // namespace tilanux::ui
