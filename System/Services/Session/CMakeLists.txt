# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(core)

set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(PkgConfig REQUIRED)
find_package(TilanuxUI REQUIRED)

include(GNUInstallDirs)
include_directories("${CMAKE_CURRENT_SOURCE_DIR}")

add_subdirectory(SessionEnvironment)
add_subdirectory(ApplicationRuntime)
add_subdirectory(ApplicationFolders)
add_subdirectory(locales)
add_subdirectory(privacy)
add_subdirectory(session)
add_subdirectory(screenrecorder)
add_subdirectory(AuthorizationAgent)
add_subdirectory(tilanux-services)

tilanux_add_translations(tilanux-core SOURCES tilanux-services session
                          DESKTOP_FILES session/tilanux-wayland.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-wayland.desktop DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/wayland-sessions/)
