# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-system-monitor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxSystem REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

add_library(monitor-backend STATIC
    src/Monitor.cpp
    src/Preferences.cpp
    src/ProcessList.cpp
    src/Textutil.cpp
)
target_include_directories(monitor-backend PUBLIC src)
target_link_libraries(monitor-backend PUBLIC Tilanux::Resources PRIVATE PkgConfig::ICU)

# The glyphs, built in.
file(GLOB SYSTEM_MONITOR_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(SYSTEM_MONITOR_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" SYSTEM_MONITOR_ICON_LIST "${SYSTEM_MONITOR_ICONS}")
add_custom_command(OUTPUT ${SYSTEM_MONITOR_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${SYSTEM_MONITOR_EMBEDDED}
            -DFILES=${SYSTEM_MONITOR_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${SYSTEM_MONITOR_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(monitor-ui STATIC
    src/views/Components.cpp
    src/views/MainWindow.cpp
    src/views/ProcessDetails.cpp
    src/views/ProcessesPage.cpp
    src/views/ResourceDetails.cpp
    ${SYSTEM_MONITOR_EMBEDDED}
)
target_include_directories(monitor-ui PUBLIC src src/views)
target_link_libraries(monitor-ui PUBLIC monitor-backend Tilanux::UI)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE SYSTEM_MONITOR_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE monitor-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-system-monitor SOURCES src DESKTOP_FILES tilanux-system-monitor.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-system-monitor.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

install(FILES org.tilanux.system-monitor.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
