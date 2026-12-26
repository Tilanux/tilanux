// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>
#include <vector>

namespace tilanux::locale {

struct KeyboardLayout
{
    // "layout" or "layout-variant", as xkeyboard-config names them.
    std::string id;
    std::string name;
};

// Every layout and variant in the xkb rules file, sorted by name. Read on
// first use.
const std::vector<KeyboardLayout>& keyboardLayouts();

// Reads a rules file such as /usr/share/X11/xkb/rules/evdev.xml.
std::vector<KeyboardLayout> readKeyboardLayouts(const std::string& path);

} // namespace tilanux::locale
