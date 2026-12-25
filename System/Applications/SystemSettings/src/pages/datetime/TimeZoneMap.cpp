// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "pages/datetime/TimeZoneMap.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>

#include "base/I18n.h"
#include "base/Locale.h"
#include "tilanux/timedate/TimeDate.h"

using namespace tilanux;
using tilanux::i18n::format;
using tilanux::i18n::tr;
using tilanux::i18n::trn;
using tilanux::timedate::TimeZoneCatalog;

namespace settings {

// Miller's cylindrical projection: the height of a latitude on the map,
// in units of the earth's radius.
static double millerY(double latitude)
{
    return 1.25 * std::log(std::tan(M_PI / 4 + 0.4 * latitude * M_PI / 180));
}

// The world map's top edge lies 81/180 of the projection's full height above
// the equator, its bottom edge at 59 degrees south, and its left edge at 168
// degrees west; positions are fractions of its size.
static double mapY(double latitude)
{
    const double top = 2 * millerY(90) * 81 / 180;
    return (top - millerY(latitude)) / (top - millerY(-59));
}

static double mapX(double longitude)
{
    return (longitude + 168) / 360;
}

static const std::chrono::time_zone* locate(const std::string& id)
{
    try {
        return std::chrono::locate_zone(id);
    } catch (const std::runtime_error&) {
        return nullptr;
    }
}

static std::chrono::sys_seconds now()
{
    return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
}

// The clock in the zone at the given UTC time, in the user's locale.
static std::string shortTime(const std::string& id, int64_t utcSeconds)
{
    const std::chrono::sys_seconds time{std::chrono::seconds(utcSeconds)};
    const int64_t local = utcSeconds + TimeZoneCatalog::offsetSeconds(id, time);
    const int64_t minutes = ((local / 60) % (24 * 60) + 24 * 60) % (24 * 60);
    return base::Locale::system().toString(base::ClockTime{int(minutes / 60), int(minutes % 60)},
                                           base::Locale::FormatType::Short);
}

TimeZoneMap::TimeZoneMap(timedate::TimeDate& timeDate)
    : m_timeDate(timeDate)
{
    m_currentTimeZone = TimeZoneCatalog::systemTimeZoneId();
    if (m_currentTimeZone.empty() || !locate(m_currentTimeZone))
        m_currentTimeZone = m_timeDate.timezone();
    m_timeDateChanged = m_timeDate.changed.connect([this] { setCurrentTimeZone(m_timeDate.timezone()); });
}

TimeZoneMap::~TimeZoneMap() = default;

int TimeZoneMap::nearestIndex(int x, int y, int width, int height) const
{
    const std::vector<timedate::TimeZone>& zones = m_catalog.zones();
    double minimumDistance = std::numeric_limits<double>::max();
    int nearest = -1;
    for (size_t i = 0; i < zones.size(); ++i) {
        const double dx = mapX(zones[i].longitude) * width - x;
        const double dy = mapY(zones[i].latitude) * height - y;
        const double distance = dx * dx + dy * dy;
        if (distance < minimumDistance) {
            minimumDistance = distance;
            nearest = int(i);
        }
    }
    return nearest;
}

void TimeZoneMap::clicked(int x, int y, int width, int height)
{
    const std::vector<timedate::TimeZone>& zones = m_catalog.zones();
    std::vector<std::string> ids;
    for (const timedate::TimeZone& zone : zones) {
        const double dx = mapX(zone.longitude) * width - x;
        const double dy = mapY(zone.latitude) * height - y;
        if (dx * dx + dy * dy <= 20)
            ids.push_back(zone.id);
    }
    if (ids.empty()) {
        const int index = nearestIndex(x, y, width, height);
        if (index != -1)
            ids.push_back(zones[size_t(index)].id);
    }

    m_currentList = std::move(ids);
    std::sort(m_currentList.begin(), m_currentList.end());
    availableListChanged.emit();
}

void TimeZoneMap::setTimeZone(const std::string& id)
{
    if (id.empty())
        return;
    m_timeDate.setTimezone(id, [this, id](const std::string& error) {
        if (error.empty())
            setCurrentTimeZone(id);
    });
}

void TimeZoneMap::setCurrentTimeZone(const std::string& id)
{
    if (id.empty() || id == m_currentTimeZone || !locate(id))
        return;
    m_currentTimeZone = id;
    currentTimeZoneChanged.emit();
}

void TimeZoneMap::select(const std::string& id)
{
    if (id.empty())
        return;
    m_currentList = {id};
    availableListChanged.emit();
}

base::PointF TimeZoneMap::position(const std::string& id, int width, int height) const
{
    if (const timedate::TimeZone* zone = m_catalog.find(id))
        return {mapX(zone->longitude) * width, mapY(zone->latitude) * height};
    return {-1, -1};
}

std::string TimeZoneMap::nearest(int x, int y, int width, int height) const
{
    const int index = nearestIndex(x, y, width, height);
    return index < 0 ? std::string() : m_catalog.zones()[size_t(index)].id;
}

std::vector<TimeZoneMap::Point> TimeZoneMap::points() const
{
    const auto time = now();
    std::vector<Point> result;
    result.reserve(m_catalog.zones().size());
    for (const timedate::TimeZone& zone : m_catalog.zones()) {
        result.push_back({zone.id, mapX(zone.longitude), mapY(zone.latitude),
                          TimeZoneCatalog::offsetSeconds(zone.id, time)});
    }
    return result;
}

TimeZoneMap::Info TimeZoneMap::info(const std::string& id) const
{
    const timedate::TimeZone* found = m_catalog.find(id);
    if (!found)
        return {};

    // Offsets are not something most people think in: the gap to the zone in
    // use, and the day when it differs, say the same thing plainly.
    const auto time = now();
    const int offset = TimeZoneCatalog::offsetSeconds(found->id, time);
    const int here = TimeZoneCatalog::offsetSeconds(m_currentTimeZone, time);
    const int gap = offset - here;

    std::string difference;
    const int hours = std::abs(gap) / 3600;
    const int minutes = std::abs(gap) % 3600 / 60;
    if (gap == 0)
        difference = tr("Same time as now");
    else if (minutes == 0)
        difference = gap > 0 ? trn("{n} hour ahead", "{n} hours ahead", hours)
                             : trn("{n} hour behind", "{n} hours behind", hours);
    else if (hours == 0)
        difference = gap > 0 ? trn("{n} min ahead", "{n} min ahead", minutes)
                             : trn("{n} min behind", "{n} min behind", minutes);
    else
        difference = format(gap > 0 ? tr("{hours} h {minutes} min ahead") : tr("{hours} h {minutes} min behind"),
                            {{"hours", std::to_string(hours)}, {"minutes", std::to_string(minutes)}});

    const auto day = [](int64_t seconds) { return int64_t(std::floor(double(seconds) / 86400.0)); };
    const int64_t utc = time.time_since_epoch().count();
    std::string dayText;
    const int64_t days = day(utc + offset) - day(utc + here);
    if (days > 0)
        dayText = tr("Tomorrow");
    else if (days < 0)
        dayText = tr("Yesterday");

    return {found->id, TimeZoneCatalog::cityName(found->id), TimeZoneCatalog::territoryName(found->country),
            offset, shortTime(found->id, utc), dayText, difference};
}

std::vector<TimeZoneMap::Info> TimeZoneMap::search(const std::string& text, int limit) const
{
    std::vector<Info> result;
    for (const std::string& id : m_catalog.search(text, limit))
        result.push_back(info(id));
    return result;
}

std::string TimeZoneMap::currentTimeZone() const
{
    return TimeZoneCatalog::cityName(m_currentTimeZone);
}

} // namespace settings
