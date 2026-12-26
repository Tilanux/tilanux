// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>

#include "base/Signal.h"
#include "pages/input/CompositorService.h"

namespace settings {

// Client of the compositor's org.tilanux.Keyboard1 service.
class Keyboard
{
public:
    Keyboard();

    bool isAvailable() const { return m_service.isAvailable(); }

    bool repeatEnabled() const;
    void setRepeatEnabled(bool enabled);
    int repeatDelay() const;
    void setRepeatDelay(int milliseconds);
    int repeatInterval() const;
    void setRepeatInterval(int milliseconds);

    std::string layout() const;
    std::string layoutName() const;
    void selectLayout(const std::string& id);

    // "pc", or "command" for the key next to the space bar working as Command.
    std::string shortcutConvention() const;
    void setShortcutConvention(const std::string& convention);

    tilanux::base::Signal<>& changed() { return m_service.changed; }

private:
    CompositorService m_service;
};

} // namespace settings
