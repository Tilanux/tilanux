// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "input/XkbTracker.h"
#include "ui/Event.h"

namespace tilanux::embedded {
inline uint32_t toolkitModifiers(const input::XkbTracker *xkb)
{
    uint32_t modifiers = ui::NoModifier;
    if (xkb->modifierActive(XKB_MOD_NAME_SHIFT))
        modifiers |= ui::ShiftModifier;
    if (xkb->modifierActive(XKB_MOD_NAME_CTRL))
        modifiers |= ui::ControlModifier;
    if (xkb->modifierActive(XKB_MOD_NAME_ALT))
        modifiers |= ui::AltModifier;
    if (xkb->modifierActive(XKB_MOD_NAME_LOGO))
        modifiers |= ui::SuperModifier;
    return modifiers;
}
inline ui::KeyEvent keyEvent(const input::XkbTracker *xkb, uint32_t code, bool repeat)
{
    ui::KeyEvent event;
    event.key = xkb->keysym(code);
    event.keycode = code;
    event.modifiers = toolkitModifiers(xkb);
    event.repeat = repeat;
    const char32_t unicode = xkb_keysym_to_utf32(event.key);
    if (unicode >= 0x20 && unicode != 0x7f) {
        char text[8] = {};
        if (xkb_keysym_to_utf8(event.key, text, sizeof(text)) > 0)
            event.text = text;
    }
    return event;
}
} // namespace tilanux::embedded
