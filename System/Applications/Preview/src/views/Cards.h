// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/FloatingCard.h"
#include "ui/View.h"

#include <functional>
#include <optional>
#include <string>

namespace tilanux::ui {
class Icon;
class Label;
}

// The Text Editor's find card without its options: the field with the
// count inside it, previous, next and close. Its owner searches.
class FindCard : public tilanux::ui::FloatingCard
{
public:
    static constexpr double implicitWidth = 360;
    static constexpr double implicitHeight = 32 + padding * 2;

    FindCard();

    void open();
    std::string text() const { return m_field->text(); }
    // Beside the text, such as "2 of 5"; red when nothing matches.
    void setCount(const std::string& count, bool notFound, bool matches);
    std::string countText() const;
    void retranslate();

    std::function<void()> onEdited;
    std::function<void(bool backwards)> onFind;
    std::function<void()> onClose;

protected:
    void layout() override;

private:
    tilanux::ui::CardField* m_field;
    tilanux::ui::Label* m_count;
    tilanux::ui::CardButton* m_previous;
    tilanux::ui::CardButton* m_next;
    tilanux::ui::CardButton* m_close;
};

// "Page" in a small card where the find card floats; Enter goes there,
// Escape closes it.
class GoToPageCard : public tilanux::ui::FloatingCard
{
public:
    static constexpr double implicitWidth = 300;
    static constexpr double implicitHeight = 32 + padding * 2;

    GoToPageCard();

    void open(int pageCount);
    void retranslate();

    // From 0.
    std::function<void(int page)> onAccepted;
    std::function<void()> onClose;

protected:
    void layout() override;

private:
    // From 0; -1 when the text is no page.
    int target() const;
    void refresh();

    tilanux::ui::CardField* m_field;
    tilanux::ui::CardButton* m_close;
    int m_pageCount = 0;
};
