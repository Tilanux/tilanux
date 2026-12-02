// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"

#include <string>

namespace titanium::ui {
class Label;
}

// The expression being typed, in large text against the right margin; its
// start slides out at the left margin once it is wider than the space
// between them. Not editable: the keypad and the keyboard change it.
class ExpressionField : public titanium::ui::View
{
public:
    static constexpr double FontSize = 20;

    ExpressionField();

    const std::string& text() const;
    void setText(const std::string& text);

    titanium::ui::Label* label() const { return m_label; }

protected:
    void layout() override;

private:
    // The space between the margins, which clips the label.
    titanium::ui::View* m_clip;
    titanium::ui::Label* m_label;
};
