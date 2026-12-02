// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace titanium::ui {
class Icon;
class Label;
class Menu;
}

namespace dialogs {

// A card row's choice, as Settings draws one: the current item's text and a
// chevron, no fill until the pointer is over it or its menu is open. Items
// can be disabled, with why after their text in the menu.
class ChoiceButton : public titanium::ui::View
{
public:
    struct Item
    {
        std::string text;
        // What the choice stands for, such as "ext4".
        std::string value;
        bool enabled = true;
        // Shown after the text of a disabled item.
        std::string reason;
    };

    ChoiceButton();
    ~ChoiceButton() override;

    void setItems(std::vector<Item> items);
    const std::vector<Item>& items() const { return m_items; }
    int currentIndex() const { return m_current; }
    // Does not call onActivated.
    void setCurrentIndex(int index);
    void setCurrentValue(const std::string& value);
    std::string currentValue() const;
    std::string currentText() const;
    bool isMenuOpen() const;

    titanium::ui::SizeF sizeHint() const override;
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    // After the user picked an item.
    std::function<void(int index)> onActivated;

protected:
    void layout() override;
    void paint(titanium::ui::Painter& painter) override;
    void enabledChanged() override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const titanium::ui::PointerEvent& event) override;
    bool keyPress(const titanium::ui::KeyEvent& event) override;

private:
    void update();
    void toggleMenu(bool fromKeyboard);

    std::vector<Item> m_items;
    int m_current = -1;
    titanium::ui::Label* m_label;
    titanium::ui::Icon* m_chevron;
    std::unique_ptr<titanium::ui::Menu> m_menu;
    bool m_hovered = false;
};

} // namespace dialogs
