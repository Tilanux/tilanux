// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include "ui/View.h"

namespace tilanux::ui {

// Shared activation for controls that paint their own content.
class ActionButton : public View
{
public:
    ActionButton();
    AccessibleRole accessibleRole() const override { return AccessibleRole::Button; }
    bool acceptsFocus() const override { return true; }
    bool acceptsPointer() const override { return true; }
    bool isPressed() const { return m_press != Press::None; }

    std::function<void()> onClicked;
    std::function<void()> onHoverChanged;
    std::function<void(PointF)> onClickedAt;

protected:
    virtual void stateChanged();
    void enabledChanged() override;
    void hoverChanged() override
    {
        stateChanged();
        if (onHoverChanged)
            onHoverChanged();
    }
    void paint(Painter& painter) override;

private:
    enum class Press { None, Pointer, Keyboard };
    void activate(PointF position);
    void setPress(Press press);
    void pointerPress(const PointerEvent& event) override;
    void pointerMove(const PointerEvent& event) override;
    void pointerRelease(const PointerEvent& event) override;
    bool keyPress(const KeyEvent& event) override;
    bool keyRelease(const KeyEvent& event) override;
    void focusOut() override;

    Press m_press = Press::None;
    bool m_tracking = false;
};

} // namespace tilanux::ui
