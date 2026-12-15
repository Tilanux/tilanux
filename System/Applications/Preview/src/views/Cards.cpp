// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Cards.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/ColorProvider.h"
#include "ui/Icon.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "ui/Painter.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;

static constexpr double kButtonSize = 28;
static constexpr double kFieldHeight = 32;
static constexpr double kSpacing = 2;

FindCard::FindCard()
    : m_field(addChild<CardField>())
    , m_count(addChild<Label>())
    , m_previous(addChild<CardButton>(kButtonSize))
    , m_next(addChild<CardButton>(kButtonSize))
    , m_close(addChild<CardButton>(kButtonSize))
{
    m_field->onTextEdited = [this] {
        if (onEdited)
            onEdited();
    };
    m_field->onReturn = [this](bool shift) {
        if (onFind)
            onFind(shift);
    };
    m_field->onEscape = [this] {
        if (onClose)
            onClose();
    };
    m_count->setFontSize(12);
    m_count->setVisible(false);
    m_previous->setGlyph("chevron-up");
    m_previous->onClicked = [this] {
        if (onFind)
            onFind(true);
    };
    m_next->setGlyph("chevron-down");
    m_next->onClicked = [this] {
        if (onFind)
            onFind(false);
    };
    m_close->setGlyph("close");
    m_close->onClicked = [this] {
        if (onClose)
            onClose();
    };
    retranslate();
    setCount({}, false, false);
}

void FindCard::retranslate()
{
    m_previous->setAccessibleName(tr("Previous Match"));
    m_next->setAccessibleName(tr("Next Match"));
    m_close->setAccessibleName(tr("Close"));
    m_field->setPlaceholder(tr("Find"));
}

void FindCard::open()
{
    setVisible(true);
    m_field->setFocus();
    m_field->selectAll();
}

void FindCard::setCount(const std::string& count, bool notFound, bool matches)
{
    m_count->setText(count);
    m_count->setVisible(!count.empty());
    m_count->setColor(notFound ? ColorRecipe(accent::red) : ColorRecipe(ColorId::DisabledText));
    m_field->setTextColor(notFound ? std::optional<ColorRecipe>(accent::red) : std::nullopt);
    m_previous->setEnabled(matches);
    m_next->setEnabled(matches);
    requestLayout();
}

std::string FindCard::countText() const
{
    return m_count->isVisible() ? m_count->text() : std::string();
}

void FindCard::layout()
{
    const double width = geometry().width - padding * 2;
    const double buttonY = padding + rounding::centeredStart(kFieldHeight, kButtonSize);
    const double fieldWidth = std::max(0.0, width - (kButtonSize + kSpacing) * 3);
    m_field->setGeometry({padding, padding, fieldWidth, kFieldHeight});
    double x = padding + fieldWidth + kSpacing;
    for (CardButton* button : {m_previous, m_next, m_close}) {
        button->setGeometry({x, buttonY, kButtonSize, kButtonSize});
        x += kButtonSize + kSpacing;
    }
    // The count inside the field, 4 from its end.
    double inside = 0;
    if (m_count->isVisible()) {
        const SizeF size = m_count->sizeHint();
        inside = size.width + 4;
        m_count->setGeometry({padding + fieldWidth - inside, padding + rounding::centeredStart(kFieldHeight, size.height),
                              size.width, size.height});
    }
    m_field->setTextMargins(Theme::current().largeSpacing, inside + 8);
}

GoToPageCard::GoToPageCard()
    : m_field(addChild<CardField>())
    , m_close(addChild<CardButton>(kButtonSize))
{
    m_close->setAccessibleName(tr("Close"));
    m_field->setValidator([](const std::string& text) {
        return std::all_of(text.begin(), text.end(), [](char c) { return (c >= '0' && c <= '9') || c == ' '; });
    });
    m_field->onTextEdited = [this] { refresh(); };
    m_field->onReturn = [this](bool) {
        const int page = target();
        if (page >= 0 && onAccepted)
            onAccepted(page);
    };
    m_field->onEscape = [this] {
        if (onClose)
            onClose();
    };
    m_close->setGlyph("close");
    m_close->onClicked = [this] {
        if (onClose)
            onClose();
    };
}

void GoToPageCard::open(int pageCount)
{
    m_pageCount = pageCount;
    setVisible(true);
    m_field->setText({});
    refresh();
    m_field->setFocus();
}

void GoToPageCard::retranslate()
{
    m_close->setAccessibleName(tr("Close"));
    refresh();
}

int GoToPageCard::target() const
{
    std::string digits;
    for (const char c : m_field->text()) {
        if (c != ' ')
            digits += c;
    }
    if (digits.empty() || digits.size() > 9)
        return -1;
    const int page = std::stoi(digits);
    return page >= 1 && page <= m_pageCount ? page - 1 : -1;
}

void GoToPageCard::refresh()
{
    // TRANSLATORS: {count} is the number of pages of the document.
    m_field->setPlaceholder(format(tr("Go to page (1\xE2\x80\x93{count})"), {{"count", std::to_string(m_pageCount)}}));
    m_field->setTextColor(!m_field->text().empty() && target() < 0 ? std::optional<ColorRecipe>(accent::red)
                                                                   : std::nullopt);
}

void GoToPageCard::layout()
{
    const double width = geometry().width - padding * 2;
    m_field->setGeometry({padding, padding, std::max(0.0, width - kSpacing - kButtonSize), kFieldHeight});
    m_close->setGeometry({padding + width - kButtonSize, padding + rounding::centeredStart(kFieldHeight, kButtonSize),
                          kButtonSize, kButtonSize});
}
