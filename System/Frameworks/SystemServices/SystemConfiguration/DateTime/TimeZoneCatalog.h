// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace tilanux::timedate {

// One zone of zone.tab: its country, IANA id and place on the globe.
struct TimeZone
{
    // ISO 3166 code, such as "US".
    std::string country;
    // IANA id, such as "America/New_York".
    std::string id;
    double latitude = 0;
    double longitude = 0;
};

// The zone.tab database and the search that System Settings' date & time page
// and the Setup Assistant share, so the catalog and the matching live in one
// place. The zones are read once when the catalog is made; the search and the
// helpers never reach the system. The coordinates let a caller place a zone on
// a world map; the matching ranks zones by city, then id, then country.
class TimeZoneCatalog
{
public:
    explicit TimeZoneCatalog(const std::string& zoneTab = "/usr/share/zoneinfo/zone.tab");

    const std::vector<TimeZone>& zones() const { return m_zones; }
    // The zone with the id, or null when the catalog does not list it.
    const TimeZone* find(const std::string& id) const;

    // The ids whose city, id or country match the text, best first, at most
    // `limit` of them; empty for blank text. The city comes before the id,
    // the id before a match inside either, and a country last.
    std::vector<std::string> search(const std::string& text, int limit = 12) const;

    // "America/Los_Angeles" reads "Los Angeles"; "UTC" stays "UTC".
    static std::string cityName(const std::string& id);
    // The territory's name in the user's locale, "United States" for "US".
    static std::string territoryName(const std::string& code);
    // The zone's offset east of UTC at the time, zero when the zone is
    // unknown to the system's time zone database.
    static int offsetSeconds(const std::string& id, std::chrono::sys_seconds time);
    // The zone /etc/localtime names; empty when it names none.
    static std::string systemTimeZoneId(const std::string& localtime = "/etc/localtime");

private:
    std::vector<TimeZone> m_zones;
};

} // namespace tilanux::timedate
