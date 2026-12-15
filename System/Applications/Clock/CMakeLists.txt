# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-clock VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(Threads REQUIRED)

# The glyphs, built in: icons/*.svg and every module's icons/<module>/*.svg,
# each by its file name without the suffix.
file(GLOB_RECURSE CLOCK_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(CLOCK_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" CLOCK_ICON_LIST "${CLOCK_ICONS}")
add_custom_command(OUTPUT ${CLOCK_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${CLOCK_EMBEDDED}
            -DFILES=${CLOCK_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${CLOCK_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

# What every page builds on: the page contract, its context and the shared style.
add_library(clock-page STATIC
    src/Page.cpp
    src/PageContext.cpp
    src/Style.cpp
    ${CLOCK_EMBEDDED}
)
target_include_directories(clock-page PUBLIC src)
target_link_libraries(clock-page PUBLIC Tilanux::UI Threads::Threads)

# The modules, each a static library of its own when its directory has a
# CMakeLists.txt: clock-world, clock-store, clock-alarms, clock-service,
# clock-stopwatch, clock-timers.
set(CLOCK_MODULES world store alarms service stopwatch timers)
foreach(module ${CLOCK_MODULES})
    if(EXISTS ${PROJECT_SOURCE_DIR}/src/${module}/CMakeLists.txt)
        add_subdirectory(src/${module})
    endif()
endforeach()

add_library(clock-ui STATIC
    src/Application.cpp
    src/ClockWindow.cpp
    src/HeaderBar.cpp
    src/Pages.cpp
)
target_include_directories(clock-ui PUBLIC src)
target_link_libraries(clock-ui PUBLIC clock-page)
# A page whose module is not built yet shows as a placeholder.
foreach(module world alarms stopwatch timers)
    if(TARGET clock-${module})
        string(TOUPPER ${module} upper)
        target_link_libraries(clock-ui PUBLIC clock-${module})
        target_compile_definitions(clock-ui PRIVATE CLOCK_HAS_${upper})
    endif()
endforeach()

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE CLOCK_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE clock-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The alarm service calls the application (RepeatTimer, open) and starts it if need be.
configure_file(org.tilanux.Clock.service.in ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Clock.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Clock.service DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

tilanux_add_translations(tilanux-clock SOURCES src
    DESKTOP_FILES tilanux-clock.desktop src/service/tilanux-clock-alarms.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-clock.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.clock.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
