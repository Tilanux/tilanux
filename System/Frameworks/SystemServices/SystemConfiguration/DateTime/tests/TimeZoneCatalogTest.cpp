// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <chrono>

#include "tilanux/timedate/TimeZoneCatalog.h"

using namespace tilanux::timedate;

namespace {

// The real zone.tab the system ships; without it the catalog is empty.
class TimeZoneCatalogTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (m_catalog.zones().empty())
            GTEST_SKIP() << "No /usr/share/zoneinfo/zone.tab on the builder";
    }

    TimeZoneCatalog m_catalog;
};

} // namespace

TEST_F(TimeZoneCatalogTest, FindsAndListsZones)
{
    EXPECT_GT(m_catalog.zones().size(), 300u);
    ASSERT_NE(m_catalog.find("Asia/Singapore"), nullptr);
    EXPECT_EQ(m_catalog.find("Asia/Singapore")->country, "SG");
    EXPECT_EQ(m_catalog.find("Nowhere/Land"), nullptr);
}

TEST_F(TimeZoneCatalogTest, NamesCitiesAndTerritories)
{
    EXPECT_EQ(TimeZoneCatalog::cityName("America/Los_Angeles"), "Los Angeles");
    EXPECT_EQ(TimeZoneCatalog::cityName("UTC"), "UTC");
    EXPECT_EQ(TimeZoneCatalog::territoryName("US"), "United States");
    EXPECT_EQ(TimeZoneCatalog::territoryName("SG"), "Singapore");
}

TEST_F(TimeZoneCatalogTest, RanksSearchByCityThenIdThenCountry)
{
    // The city before the id, a country code match among the results.
    const auto newYork = m_catalog.search("new york");
    ASSERT_FALSE(newYork.empty());
    EXPECT_EQ(newYork.front(), "America/New_York");

    const auto byCode = m_catalog.search("  sg ");
    ASSERT_FALSE(byCode.empty());
    EXPECT_EQ(byCode.front(), "Asia/Singapore");

    // The limit caps a broad query.
    EXPECT_EQ(m_catalog.search("america").size(), 12u);
    EXPECT_EQ(m_catalog.search("america", 5).size(), 5u);

    EXPECT_TRUE(m_catalog.search("   ").empty());
    EXPECT_TRUE(m_catalog.search("no such place").empty());
}

TEST_F(TimeZoneCatalogTest, OffsetFollowsTheZone)
{
    // Kolkata keeps a fixed +05:30 the year round, so any instant serves.
    const std::chrono::sys_seconds time{std::chrono::seconds(1'700'000'000)};
    EXPECT_EQ(TimeZoneCatalog::offsetSeconds("Asia/Kolkata", time), 5 * 3600 + 1800);
    EXPECT_EQ(TimeZoneCatalog::offsetSeconds("Nowhere/Land", time), 0);
}
