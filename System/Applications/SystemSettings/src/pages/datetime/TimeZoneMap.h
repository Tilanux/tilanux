// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

#include "base/Geometry.h"
#include "base/Signal.h"
#include "tilanux/timedate/TimeZoneCatalog.h"

namespace tilanux::timedate {
class TimeDate;
}

namespace settings {

// Every zone of the shared catalog placed on the world map, and the zones a
// click on the map picks. The catalog and the search live once in the
// SystemConfiguration time-zone client; this adds only the map's geometry and
// the words that describe a zone against the one in use.
class TimeZoneMap
{
public:
    struct Point
    {
        std::string id;
        // Fractions of the map's size.
        double x = 0;
        double y = 0;
        int offsetSeconds = 0;
    };

    struct Info
    {
        std::string id;
        std::string name;
        std::string region;
        int offsetSeconds = 0;
        // The wall clock there now.
        std::string time;
        // "Tomorrow" or "Yesterday" when its date is not today's here.
        std::string day;
        // The gap to the zone in use, in words.
        std::string difference;
    };

    explicit TimeZoneMap(tilanux::timedate::TimeDate& timeDate);
    ~TimeZoneMap();

    // Picks the zones close enough to a click on a map of the given size, or
    // the nearest one.
    void clicked(int x, int y, int width, int height);
    // Asks timedated to use the zone.
    void setTimeZone(const std::string& id);
    // Makes the zone the only candidate, as a click on its spot would.
    void select(const std::string& id);

    // Where the zone sits on a map of the given size; (-1, -1) if unknown.
    tilanux::base::PointF position(const std::string& id, int width, int height) const;
    // The zone nearest to a point on a map of the given size; empty if there
    // are no zones.
    std::string nearest(int x, int y, int width, int height) const;
    std::vector<Point> points() const;
    // Empty when the zone is unknown.
    Info info(const std::string& id) const;
    // Zones whose id, city or country matches the text, best first.
    std::vector<Info> search(const std::string& text, int limit = 12) const;

    // The city of the zone in use, and its id.
    std::string currentTimeZone() const;
    const std::string& currentTimeZoneId() const { return m_currentTimeZone; }
    // The candidates of the last click or selection, sorted.
    const std::vector<std::string>& availableList() const { return m_currentList; }

    tilanux::base::Signal<> availableListChanged;
    tilanux::base::Signal<> currentTimeZoneChanged;

private:
    void setCurrentTimeZone(const std::string& id);
    int nearestIndex(int x, int y, int width, int height) const;

    tilanux::timedate::TimeDate& m_timeDate;
    tilanux::timedate::TimeZoneCatalog m_catalog;
    tilanux::base::Subscription m_timeDateChanged;
    std::string m_currentTimeZone;
    std::vector<std::string> m_currentList;
};

} // namespace settings
