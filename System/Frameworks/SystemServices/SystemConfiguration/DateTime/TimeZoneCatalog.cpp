// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "tilanux/timedate/TimeZoneCatalog.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

#include <unicode/unistr.h>
#include <unistd.h>

#include "base/File.h"
#include "base/Locale.h"

namespace tilanux::timedate {

// One coordinate of zone.tab's ISO 6709 location, sign then degrees, minutes
// and optional seconds: "+3130" or "-0583506", with `degreeDigits` of 2 for a
// latitude and 3 for a longitude.
static double iso6709Degrees(const std::string& text, size_t degreeDigits)
{
    if (text.empty() || (text[0] != '+' && text[0] != '-'))
        return 0.0;
    const size_t digits = text.size() - 1;
    if (digits != degreeDigits + 2 && digits != degreeDigits + 4)
        return 0.0;

    const auto field = [&text](size_t at, size_t length) { return std::atoi(text.substr(at, length).c_str()); };
    const double minutes = field(1 + degreeDigits, 2);
    const double seconds = digits == degreeDigits + 4 ? field(3 + degreeDigits, 2) : 0;
    const double degrees = field(1, degreeDigits) + minutes / 60 + seconds / 3600;
    return text[0] == '-' ? -degrees : degrees;
}

static const std::chrono::time_zone* locate(const std::string& id)
{
    try {
        return std::chrono::locate_zone(id);
    } catch (const std::runtime_error&) {
        return nullptr;
    }
}

static icu::UnicodeString folded(const std::string& text)
{
    icu::UnicodeString string = icu::UnicodeString::fromUTF8(text);
    string.foldCase();
    return string;
}

static bool startsWithFolded(const std::string& text, const icu::UnicodeString& needle)
{
    return folded(text).startsWith(needle);
}

static bool containsFolded(const std::string& text, const icu::UnicodeString& needle)
{
    return folded(text).indexOf(needle) >= 0;
}

static std::string trimmed(const std::string& text)
{
    const size_t start = text.find_first_not_of(" \t\n\r\f\v");
    if (start == std::string::npos)
        return {};
    return text.substr(start, text.find_last_not_of(" \t\n\r\f\v") - start + 1);
}

TimeZoneCatalog::TimeZoneCatalog(const std::string& zoneTab)
{
    const auto contents = base::file::read(zoneTab);
    if (!contents)
        return;
    std::istringstream lines(*contents);
    std::string line;
    while (std::getline(lines, line)) {
        if (line.starts_with('#'))
            continue;
        std::vector<std::string> parts;
        std::istringstream fields(line);
        std::string field;
        while (std::getline(fields, field, '\t'))
            parts.push_back(field);
        if (parts.size() < 3)
            continue;

        const std::string& coordinate = parts[1];
        size_t index = coordinate.find('+', 3);
        if (index == std::string::npos)
            index = coordinate.find('-', 3);
        m_zones.push_back({parts[0], parts[2], iso6709Degrees(coordinate.substr(0, index), 2),
                           index == std::string::npos ? 0.0 : iso6709Degrees(coordinate.substr(index), 3)});
    }
}

const TimeZone* TimeZoneCatalog::find(const std::string& id) const
{
    for (const TimeZone& zone : m_zones) {
        if (zone.id == id)
            return &zone;
    }
    return nullptr;
}

std::vector<std::string> TimeZoneCatalog::search(const std::string& text, int limit) const
{
    const std::string trimmedText = trimmed(text);
    if (trimmedText.empty())
        return {};
    const icu::UnicodeString needle = folded(trimmedText);

    struct Match
    {
        int rank;
        const TimeZone* zone;
    };
    std::vector<Match> matches;
    for (const TimeZone& zone : m_zones) {
        // "New_York" is typed as "new york"; the country code as "US".
        std::string id = zone.id;
        std::replace(id.begin(), id.end(), '_', ' ');
        const std::string city = cityName(zone.id);
        const std::string country = territoryName(zone.country);
        int rank = -1;
        if (startsWithFolded(city, needle))
            rank = 0;
        else if (startsWithFolded(id, needle))
            rank = 1;
        else if (containsFolded(city, needle) || containsFolded(id, needle))
            rank = 2;
        else if (startsWithFolded(country, needle) || folded(zone.country) == needle)
            rank = 3;
        if (rank >= 0)
            matches.push_back({rank, &zone});
    }
    std::stable_sort(matches.begin(), matches.end(), [](const Match& a, const Match& b) {
        return a.rank != b.rank ? a.rank < b.rank : a.zone->id < b.zone->id;
    });

    std::vector<std::string> result;
    for (const Match& match : matches) {
        if (int(result.size()) >= limit)
            break;
        result.push_back(match.zone->id);
    }
    return result;
}

std::string TimeZoneCatalog::cityName(const std::string& id)
{
    const size_t index = id.rfind('/');
    std::string city = index == std::string::npos ? id : id.substr(index + 1);
    // "Los_Angeles" is written that way in the database only.
    std::replace(city.begin(), city.end(), '_', ' ');
    return city;
}

std::string TimeZoneCatalog::territoryName(const std::string& code)
{
    return base::Locale::territoryName(code);
}

int TimeZoneCatalog::offsetSeconds(const std::string& id, std::chrono::sys_seconds time)
{
    const std::chrono::time_zone* zone = locate(id);
    return zone ? int(zone->get_info(time).offset.count()) : 0;
}

std::string TimeZoneCatalog::systemTimeZoneId(const std::string& localtime)
{
    char target[512];
    const ssize_t size = readlink(localtime.c_str(), target, sizeof(target) - 1);
    if (size <= 0)
        return {};
    const std::string path(target, size_t(size));
    const size_t at = path.find("zoneinfo/");
    return at == std::string::npos ? std::string() : path.substr(at + 9);
}

} // namespace tilanux::timedate
