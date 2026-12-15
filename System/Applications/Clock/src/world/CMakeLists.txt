# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(PkgConfig REQUIRED)
pkg_check_modules(ClockWorldIcu REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

# The cities, their times and the user's list: no window.
add_library(clock-world-logic STATIC
    Cities.cpp
    CityDatabase.cpp
    Settle.cpp
    Sky.cpp
    ZoneTime.cpp
)
target_include_directories(clock-world-logic PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(clock-world-logic
    PUBLIC Tilanux::Foundation
    PRIVATE PkgConfig::ClockWorldIcu)

# The page.
add_library(clock-world STATIC
    AddCityDialog.cpp
    CardGrid.cpp
    CityCard.cpp
    ClockFace.cpp
    EmptyState.cpp
    FrameDriver.cpp
    Palette.cpp
    WorldClockPage.cpp
)
target_link_libraries(clock-world PUBLIC clock-world-logic clock-page)
