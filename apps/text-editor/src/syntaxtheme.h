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
    titanium::ui::Color background;
    titanium::ui::Color text;
    titanium::ui::Color gutterText;
    titanium::ui::Color currentLine;
    titanium::ui::Color selection;
    titanium::ui::Color match;
    titanium::ui::Color currentMatch;
    titanium::ui::Color bracket;
    titanium::ui::Color whitespace;
    titanium::ui::Color styles[int(SyntaxStyle::Count)];

    static SyntaxTheme theme(bool dark, titanium::ui::Color accent);
    // The background the theme gives the text area, which the window takes.
    static titanium::ui::Color windowBackground(bool dark);
};

#endif
