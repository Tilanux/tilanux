// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "base/Strings.h"
#include "ui/CellLayout.h"
#include "ui/ListView.h"
#include "ui/SearchField.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace strings = tilanux::base::strings;

static constexpr double kTallRowsShown = 3.5;
static constexpr double kFieldHeight = 36;
static constexpr double kSearchGap = 12;
TimeZonePage::TimeZonePage()
{
    setThemeIcon("preferences-system-time");
    setTitle(tr("Choose Your Time Zone"));
    setSubtitle(tr("The clock follows the time zone. You can change it later in Settings."));

    m_zones = loadTimeZones();
    const std::string current = currentTimeZone();
    for (size_t i = 0; i < m_zones.size(); ++i) {
        if (m_zones[i].id == current)
            m_selected = int(i);
    }

    m_search = content()->addChild<SearchField>(tr("Search for a city or country"));
    m_search->setFill(cardColor());
    m_card = content()->addChild<Card>();
    m_list = addChoiceList(m_card, ChoiceRow::kTallHeight);
    m_list->selectedRow = [this]() -> std::optional<size_t> {
        if (m_selected < 0)
            return {};
        const auto found = std::find(m_shown.begin(), m_shown.end(), size_t(m_selected));
        if (found == m_shown.end())
            return {};
        return size_t(found - m_shown.begin());
    };
    m_list->onSelect = [this](size_t row) {
        if (row < m_shown.size())
            select(int(m_shown[row]));
    };
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const size_t index = m_shown[row];
        const TimeZone& zone = m_zones[index];
        choice->setTitle(zone.city);
        choice->setDetail(zone.country.empty() || zone.country == zone.city ? zone.offset
                                                                             : zone.country + " · " + zone.offset);
        choice->setSelected(int(index) == m_selected);
        choice->setSeparatorVisible(row + 1 < m_shown.size());
        choice->onClicked = [this, index] { select(int(index)); };
    };
    // TRANSLATORS: Where the cities found would be listed, when the search finds none.
    m_empty = addLabel(m_card, tr("No Results"), 14);
    m_empty->setTextAlignment(Label::TextAlignment::Center);

    m_search->onTextChanged = [this] { filter(); };
    m_search->onAccepted = [this] {
        if (!strings::trimmed(m_search->text()).empty() && !m_shown.empty())
            select(int(m_shown.front()));
    };
    filter();
}

const TimeZone* TimeZonePage::selectedZone() const
{
    if (m_selected < 0 || size_t(m_selected) >= m_zones.size()
        || std::find(m_shown.begin(), m_shown.end(), size_t(m_selected)) == m_shown.end())
        return nullptr;
    return &m_zones[size_t(m_selected)];
}

void TimeZonePage::focusSearch()
{
    m_search->setFocus();
}

void TimeZonePage::scrollToSelection()
{
    const auto found = std::find(m_shown.begin(), m_shown.end(), size_t(std::max(m_selected, 0)));
    if (m_selected < 0 || found == m_shown.end())
        return;
    // With the row before it in sight, when it has one.
    const double row = double(std::max<ptrdiff_t>(0, found - m_shown.begin() - 1));
    m_list->restoreScroll({0, row * ChoiceRow::kTallHeight});
}

void TimeZonePage::setQuery(const std::string& query)
{
    m_search->setText(query);
    filter();
}

void TimeZonePage::takeStateFrom(const TimeZonePage& other)
{
    const auto* selected = other.m_selected >= 0 && size_t(other.m_selected) < other.m_zones.size()
            ? &other.m_zones[size_t(other.m_selected)] : nullptr;
    const auto found = std::find_if(m_zones.begin(), m_zones.end(), [selected](const TimeZone& zone) {
        return selected && zone.id == selected->id;
    });
    select(found == m_zones.end() ? -1 : int(found - m_zones.begin()));
    setQuery(other.m_search->text());
    m_list->restoreScroll(other.m_list->scrollPosition());
}

void TimeZonePage::select(int index)
{
    if (index == m_selected)
        return;
    m_selected = index;
    m_list->reload();
    if (onSelectionChanged)
        onSelectionChanged();
}

void TimeZonePage::filter()
{
    const std::string& query = m_search->text();
    m_shown.clear();
    for (size_t i = 0; i < m_zones.size(); ++i) {
        if (matchesTimeZone(m_zones[i], query))
            m_shown.push_back(i);
    }
    std::stable_partition(m_shown.begin(), m_shown.end(),
                          [&](size_t index) { return cityBeginsWith(m_zones[index], query); });
    m_list->setRowCount(m_shown.size());
    m_list->reload();
    m_list->setScrollPosition({0, 0});
    m_empty->setVisible(m_shown.empty());
    if (onSelectionChanged)
        onSelectionChanged();
    requestLayout();
}

double TimeZonePage::contentHeight(double) const
{
    return kFieldHeight + kSearchGap + kTallRowsShown * ChoiceRow::kTallHeight;
}

void TimeZonePage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_search->setGeometry({0, 0, bounds.width, kFieldHeight});
    const double top = kFieldHeight + kSearchGap;
    // As tall as the cities found, and one row to say that none was.
    const double rows = std::clamp(double(m_shown.size()), 1.0, kTallRowsShown);
    m_card->setGeometry({0, top, bounds.width, rows * ChoiceRow::kTallHeight});
    m_list->setGeometry(m_card->localRect());
    const double emptyHeight = m_empty->sizeHint().height;
    m_empty->setColor(Theme::current().disabledText);
    m_empty->setGeometry({kCardPadding, rounding::centeredStart(ChoiceRow::kTallHeight, emptyHeight),
                          std::max(0.0, bounds.width - 2 * kCardPadding), emptyHeight});
}
