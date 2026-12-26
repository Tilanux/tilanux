// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// One command of a GRUB script: its words with quotes and escapes resolved
// and variables left as written ("$prefix" stays "$prefix").
using GrubCommand = std::vector<std::string>;

struct GrubMenuEntry
{
    std::string title;
    // The titles of the submenus it is in, outermost first; empty at the
    // top of the menu.
    std::vector<std::string> submenus;
    // Its body, in order. The shell keywords that only steer the script
    // (if, then, else, elif, fi, while, until, do, done, !) are dropped
    // from the start of a command, so both branches of
    // "if ...; then search A; else search B; fi" appear as search commands.
    std::vector<GrubCommand> commands;
};

struct GrubMenu
{
    std::vector<GrubMenuEntry> entries; // in file order
    // Every command outside a menu entry: at the top, in submenus and in
    // functions.
    std::vector<GrubCommand> commands;
};

// Reads the menu structure of a GRUB configuration as update-grub and
// grub-btrfs write it: menuentry and submenu blocks with their bodies,
// GRUB's quoting ('...', "..." with \$ \" \\ and line continuations,
// backslash escapes), comments, and ';' or newlines between commands. It
// does not run the script. An unterminated quote and unbalanced braces are
// failures.
Outcome<GrubMenu> parseGrubMenu(std::string_view script);

} // namespace tilanux::recovery
