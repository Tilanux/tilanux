// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "ui/ActionButton.h"

#include "ui/ColorProvider.h"
#include "ui/Keys.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

namespace tilanux::ui {

ActionButton::ActionButton()
{
    setTracksHover(true);
}

void ActionButton::paint(Painter& painter)
{
    if (hasVisibleFocus())
        painter.drawRoundedRect(localRect(), {Theme::current().smallRadius}, {0, 0, 0, 0},
                                2, color(ColorId::ButtonFocusRing));
}

void ActionButton::stateChanged()
{
    requestPaint();
}

void ActionButton::enabledChanged()
{
    m_press = Press::None;
    m_tracking = false;
    stateChanged();
    requestLayout();
}

void ActionButton::focusOut()
{
    if (m_press == Press::Keyboard)
        setPress(Press::None);
}

void ActionButton::setPress(Press press)
{
    if (m_press == press)
        return;
    m_press = press;
    stateChanged();
}

void ActionButton::activate(PointF position)
{
    if (onClickedAt) {
        auto callback = onClickedAt;
        callback(mapToWindow(position));
    } else if (onClicked) {
        auto callback = onClicked;
        callback();
    }
}

void ActionButton::pointerPress(const PointerEvent& event)
{
    if (event.button != MouseButton::Left || !isEnabled() || m_press == Press::Keyboard)
        return;
    m_tracking = true;
    setPress(Press::Pointer);
}

void ActionButton::pointerMove(const PointerEvent& event)
{
    if (m_tracking)
        setPress(localRect().contains(event.position) ? Press::Pointer : Press::None);
}

void ActionButton::pointerRelease(const PointerEvent& event)
{
    if (!m_tracking || event.button != MouseButton::Left)
        return;
    m_tracking = false;
    setPress(Press::None);
    if (isEnabled() && localRect().contains(event.position))
        activate(event.position);
}

bool ActionButton::keyPress(const KeyEvent& event)
{
    if (!isEnabled() || event.modifiers != NoModifier || m_tracking)
        return false;
    if (event.key == key::Space) {
        if (!event.repeat)
            setPress(Press::Keyboard);
        return true;
    }
    if (event.key != key::Return && event.key != key::KeypadEnter)
        return false;
    if (!event.repeat && !isPressed())
        activate({geometry().width / 2, geometry().height / 2});
    return true;
}

bool ActionButton::keyRelease(const KeyEvent& event)
{
    if (event.key != key::Space || m_press != Press::Keyboard)
        return false;
    setPress(Press::None);
    if (isEnabled())
        activate({geometry().width / 2, geometry().height / 2});
    return true;
}

} // namespace tilanux::ui
