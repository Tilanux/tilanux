# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-calendar VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBICAL REQUIRED IMPORTED_TARGET libical)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)

add_library(calendar-core STATIC
    src/CalendarModel.cpp
    src/CalendarStore.cpp
    src/Color.cpp
    src/DateTime.cpp
    src/Download.cpp
    src/EventFile.cpp
    src/Eventlayout.cpp
    src/Holidayfeeds.cpp
    src/Localedata.cpp
    src/Reminders.cpp
    src/Sha1.cpp
    src/Subscriptions.cpp
    src/Text.cpp
    src/Timezones.cpp
    src/Trash.cpp
    src/Userdirs.cpp
    src/UUID.cpp
)
target_include_directories(calendar-core PUBLIC src)
target_link_libraries(calendar-core PUBLIC Tilanux::LaunchServices PkgConfig::LIBICAL PkgConfig::ICU PkgConfig::CURL)

add_library(calendar-ui STATIC
    src/ui/CalendarRoot.cpp
    src/ui/CalendarWindow.cpp
    src/ui/Colors.cpp
    src/ui/Dialogs.cpp
    src/ui/EventDialog.cpp
    src/ui/Eventviews.cpp
    src/ui/Glyphs.cpp
    src/ui/HeaderBar.cpp
    src/ui/MiniMonth.cpp
    src/ui/MonthView.cpp
    src/ui/SearchResults.cpp
    src/ui/Sidebar.cpp
    src/ui/TimeGridView.cpp
    src/ui/YearView.cpp
)
target_link_libraries(calendar-ui PUBLIC calendar-core Tilanux::UI)

add_executable(tilanux-calendar src/Main.cpp)
target_compile_definitions(tilanux-calendar PRIVATE CALENDAR_VERSION="${PROJECT_VERSION}")
target_link_libraries(tilanux-calendar PRIVATE calendar-ui)

add_executable(tilanux-calendar-reminders
    src/Remindersmain.cpp
    src/ReminderService.cpp
)
target_link_libraries(tilanux-calendar-reminders PRIVATE calendar-core)

install(TARGETS tilanux-calendar tilanux-calendar-reminders RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-calendar SOURCES src
                          DESKTOP_FILES tilanux-calendar.desktop tilanux-calendar-reminders.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-calendar.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-calendar-reminders.desktop
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.calendar.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    add_subdirectory(tests)
endif()
