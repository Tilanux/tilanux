// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Calculator.h"

#include "ui/ActionButton.h"

#include <functional>
#include <string>
#include <vector>

namespace tilanux::ui {
class Icon;
class Label;
}

// A key of the keypad: a round plate as large as the key, with a label or a glyph.
class KeypadButton : public tilanux::ui::ActionButton
{
public:
    enum class Kind {
        Digit,
        // AC, %, backspace and the operators, on a plate a shade darker.
        Operator,
        // The = key.
        Accent,
    };

    KeypadButton(const std::string& text, Kind kind, const std::string& glyph = {});

    Kind kind() const { return m_kind; }
    bool isPressed() const { return ActionButton::isPressed() || m_keyDown; }
    // Shown pressed while a keyboard key holds it.
    void setKeyDown(bool down);
    void setText(const std::string& text);

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    Kind m_kind;
    tilanux::ui::Label* m_label = nullptr;
    tilanux::ui::Icon* m_icon = nullptr;
    // The glyph's size as a share of the key's.
    double m_glyphScale = 0.29;
    bool m_keyDown = false;
};

// The standard keypad: four columns and five rows of round keys, as large as
// the width or the height allows, centred.
class Keypad : public tilanux::ui::View
{
public:
    // What the keys send: the digits and operators as they read, Clear for
    // C/AC and Backspace for the backspace key, as the calculator takes them.
    static constexpr const char* Clear = Calculator::Clear.data();
    static constexpr const char* Backspace = Calculator::Backspace.data();

    Keypad();

    // The height that fits keys as large as the width allows.
    static double fittingHeight(double width);

    const std::vector<KeypadButton*>& buttons() const { return m_buttons; }
    KeypadButton* button(const std::string& key) const;

    std::function<void(const std::string& key)> onPressed;

protected:
    void layout() override;
    void paint(tilanux::ui::Painter& painter) override;

private:
    std::vector<KeypadButton*> m_buttons;
    std::vector<std::string> m_keys;
};
