# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

clock_add_test(clock-world-logic-tests logic
    SOURCES
        CitiesTest.cpp
        SettleTest.cpp
        CityDatabaseTest.cpp
        SkyTest.cpp
        ZoneTimeTest.cpp
    LIBRARIES clock-world-logic)
