// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "tilanux/timedate/TimeDate.h"
#include "tilanux/timedate/TimeZoneCatalog.h"
#include "ui/SearchField.h"
#include "ui/Switch.h"

#include <algorithm>

using namespace tilanux::ui;
using tilanux::i18n::tr;

namespace tilanux::setup {

static constexpr double kZoneRowsShown = 5;
static constexpr double kControlHeight = 30;
static constexpr double kGap = 10;
static constexpr int kSearchLimit = 30;

DateTimePage::DateTimePage(timedate::TimeDate& timeDate, const timedate::TimeZoneCatalog& zones)
    : m_timeDate(timeDate)
    , m_zones(zones)
{
    setThemeIcon("preferences-system-time");
    if (m_zones.find(m_timeDate.timezone()))
        m_zone = m_timeDate.timezone();

    m_search = content()->addChild<SearchField>();
    m_search->onTextChanged = [this] { filter(); };
    m_card = content()->addChild<AssistantCard>();
    m_list = addChoiceList(m_card, ChoiceRow::kTallHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const std::string& id = m_shown[row];
        const timedate::TimeZone* zone = m_zones.find(id);
        choice->setTitle(timedate::TimeZoneCatalog::cityName(id));
        choice->setDetail(zone ? timedate::TimeZoneCatalog::territoryName(zone->country) : id);
        choice->setSelected(id == m_zone);
        choice->setSeparatorVisible(row + 1 < m_shown.size());
        choice->onClicked = [this, row] { select(row); };
    };
    m_list->selectedRow = [this]() -> std::optional<size_t> {
        const auto it = std::find(m_shown.begin(), m_shown.end(), m_zone);
        return it == m_shown.end() ? std::nullopt : std::optional<size_t>(size_t(it - m_shown.begin()));
    };
    m_list->onSelect = [this](size_t row) { select(row); };

    // Offered only where a network time service is installed.
    m_automatic = content()->addChild<Switch>();
    m_automatic->setVisible(m_timeDate.canNtp());
    m_automatic->setChecked(m_timeDate.canNtp());
    retranslate();
    filter();
}

void DateTimePage::setTerritory(const std::string& territory)
{
    if (territory == m_territory)
        return;
    m_territory = territory;
    // The region's first zone is shown chosen until the user picks one; it
    // is applied only when the user continues.
    for (const timedate::TimeZone& zone : m_zones.zones()) {
        if (zone.country == m_territory) {
            m_zone = zone.id;
            break;
        }
    }
    filter();
    if (onChanged)
        onChanged();
}

std::string DateTimePage::zoneName() const
{
    return m_zone.empty() ? std::string() : timedate::TimeZoneCatalog::cityName(m_zone);
}

void DateTimePage::apply(AppliedCallback done)
{
    if (m_zone.empty()) {
        done(tr("Choose a time zone."));
        return;
    }
    if (!m_timeDate.canNtp()) {
        m_timeDate.setTimezone(m_zone, std::move(done));
        return;
    }
    const bool automatic = m_automatic->isChecked();
    m_timeDate.setTimezone(m_zone, [this, automatic, done](const std::string& error) {
        if (!error.empty()) {
            done(error);
            return;
        }
        m_timeDate.setNtp(automatic, done);
    });
}

void DateTimePage::retranslate()
{
    setTitle(tr("Date and Time"));
    setSubtitle(tr("Choose your time zone by a city near you."));
    m_search->setPlaceholder(tr("Search for a city"));
    m_search->setAccessibleName(tr("Search for a city"));
    m_list->setAccessibleName(tr("Time Zone"));
    m_automatic->setText(tr("Set the time automatically"));
    m_list->reload();
}

void DateTimePage::focusFirst()
{
    m_search->setFocus(FocusReason::Keyboard);
}

void DateTimePage::filter()
{
    const std::string query = m_search->text();
    if (!query.empty()) {
        m_shown = m_zones.search(query, kSearchLimit);
    } else {
        // The chosen zone, then the region's.
        m_shown.clear();
        if (!m_zone.empty())
            m_shown.push_back(m_zone);
        for (const timedate::TimeZone& zone : m_zones.zones()) {
            if (zone.country == m_territory && zone.id != m_zone)
                m_shown.push_back(zone.id);
        }
    }
    m_list->setRowCount(m_shown.size());
    m_list->reload();
}

void DateTimePage::select(size_t row)
{
    m_list->setFocus();
    if (row >= m_shown.size() || m_shown[row] == m_zone)
        return;
    m_zone = m_shown[row];
    m_list->reload();
    if (onChanged)
        onChanged();
}

double DateTimePage::contentHeight(double) const
{
    const double automatic = m_automatic->isVisible() ? kGap + kControlHeight : 0;
    return kControlHeight + kGap + kZoneRowsShown * ChoiceRow::kTallHeight + automatic;
}

void DateTimePage::layoutContent()
{
    const RectF bounds = content()->localRect();
    const double automatic = m_automatic->isVisible() ? kGap + kControlHeight : 0;
    m_search->setGeometry({0, 0, bounds.width, kControlHeight});
    const double top = kControlHeight + kGap;
    const double listHeight = std::max(0.0, bounds.height - top - automatic);
    m_card->setGeometry({0, top, bounds.width, listHeight});
    m_list->setGeometry(m_card->localRect());
    m_automatic->setGeometry({0, top + listHeight + kGap, bounds.width, kControlHeight});
}

} // namespace tilanux::setup
