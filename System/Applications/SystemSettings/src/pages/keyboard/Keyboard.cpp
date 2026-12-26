// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "pages/keyboard/Keyboard.h"

#include <cstdio>

#include "tilanux/locale/KeyboardLayouts.h"

namespace settings {

Keyboard::Keyboard()
    : m_service("org.tilanux.Keyboard1")
{
}

bool Keyboard::repeatEnabled() const
{
    return m_service.boolValue("repeatEnabled", true);
}

void Keyboard::setRepeatEnabled(bool enabled)
{
    m_service.call("setRepeatEnabled", enabled);
}

int Keyboard::repeatDelay() const
{
    return m_service.intValue("repeatDelay", 0);
}

void Keyboard::setRepeatDelay(int milliseconds)
{
    m_service.call("setRepeatDelay", int32_t(milliseconds));
}

int Keyboard::repeatInterval() const
{
    return m_service.intValue("repeatInterval", 0);
}

void Keyboard::setRepeatInterval(int milliseconds)
{
    m_service.call("setRepeatInterval", int32_t(milliseconds));
}

std::string Keyboard::layout() const
{
    return m_service.stringValue("layout");
}

std::string Keyboard::layoutName() const
{
    const std::string id = layout();
    for (const tilanux::locale::KeyboardLayout& entry : tilanux::locale::keyboardLayouts()) {
        if (entry.id == id)
            return entry.name;
    }
    return id;
}

void Keyboard::selectLayout(const std::string& id)
{
    m_service.callWithReply("setLayout", [this, id](const tilanux::base::dbus::Reply& reply) {
        if (!reply.isError() && !reply.value<bool>().value_or(false))
            fprintf(stderr, "Cannot select keyboard layout %s\n", id.c_str());
        m_service.changed.emit();
    }, id);
}

std::string Keyboard::shortcutConvention() const
{
    return m_service.isAvailable() ? m_service.stringValue("shortcutConvention") : "pc";
}

void Keyboard::setShortcutConvention(const std::string& convention)
{
    m_service.call("setShortcutConvention", convention);
}

} // namespace settings
