// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#ifndef SYNTAXTHEME_H
#define SYNTAXTHEME_H

#include "syntax.h"

#include "ui/geometry.h"

// The text area's own colours and one per syntax style, in a light and a dark
// variant that follow the system appearance.
struct SyntaxTheme
{
    tilanux::ui::Color background;
    tilanux::ui::Color text;
    tilanux::ui::Color gutterText;
    tilanux::ui::Color currentLine;
    tilanux::ui::Color selection;
    tilanux::ui::Color match;
    tilanux::ui::Color currentMatch;
    tilanux::ui::Color bracket;
    tilanux::ui::Color whitespace;
    tilanux::ui::Color styles[int(SyntaxStyle::Count)];

    static SyntaxTheme theme(bool dark, tilanux::ui::Color accent);
    // The background the theme gives the text area, which the window takes.
    static tilanux::ui::Color windowBackground(bool dark);
};

#endif
