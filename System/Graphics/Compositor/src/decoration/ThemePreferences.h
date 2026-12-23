// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "platform/Appearance.h"

namespace tilanux::decoration {
class Theme;

class ThemePreferences
{
public:
    explicit ThemePreferences(Theme &theme);

private:
    void apply();
    Theme &m_theme;
    ui::AppearanceSubscription m_preferences;
    base::Subscription m_changes;
};

} // namespace tilanux::decoration
