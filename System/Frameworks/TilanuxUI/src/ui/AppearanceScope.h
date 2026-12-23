// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/Theme.h"

namespace tilanux::ui {

// Stack discipline matters when a view paints a child or grabs another window.
class AppearanceScope
{
public:
    explicit AppearanceScope(std::optional<bool> dark);
    ~AppearanceScope();
    AppearanceScope(const AppearanceScope&) = delete;
    AppearanceScope& operator=(const AppearanceScope&) = delete;

private:
    std::optional<bool> m_previous;
};

} // namespace tilanux::ui
