# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-video-player VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(Mpv REQUIRED IMPORTED_TARGET mpv>=2.0)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

add_library(player-backend STATIC
    src/Application.cpp
    src/DurationProbe.cpp
    src/Languages.cpp
    src/MprisServer.cpp
    src/Mpvlibrary.cpp
    src/MpvNode.cpp
    src/Player.cpp
    src/PlayerSettings.cpp
    src/Playlist.cpp
    src/ResumeStore.cpp
    src/SleepInhibitor.cpp
    src/SoftwareVideo.cpp
    src/Thumbnailer.cpp
    src/Tracks.cpp
    src/Urls.cpp
)
target_include_directories(player-backend PUBLIC src)
# libmpv is opened on first use (src/Mpvlibrary.cpp); only its headers are needed here.
target_include_directories(player-backend PUBLIC ${Mpv_INCLUDE_DIRS})
target_link_libraries(player-backend PUBLIC Tilanux::UI ${CMAKE_DL_LIBS} PRIVATE PkgConfig::ICU)

# The glyphs, built in.
file(GLOB VIDEO_PLAYER_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(VIDEO_PLAYER_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" VIDEO_PLAYER_ICON_LIST "${VIDEO_PLAYER_ICONS}")
add_custom_command(OUTPUT ${VIDEO_PLAYER_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${VIDEO_PLAYER_EMBEDDED}
            -DFILES=${VIDEO_PLAYER_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${VIDEO_PLAYER_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(player-ui STATIC
    src/views/ControlBar.cpp
    src/views/Dialogs.cpp
    src/views/MainWindow.cpp
    src/views/Pages.cpp
    src/views/SidePanel.cpp
    src/views/VideoView.cpp
    src/views/Widgets.cpp
    ${VIDEO_PLAYER_EMBEDDED}
)
target_include_directories(player-ui PUBLIC src src/views)
target_link_libraries(player-ui PUBLIC player-backend Tilanux::UI)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE VIDEO_PLAYER_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE player-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-video-player SOURCES src DESKTOP_FILES tilanux-video-player.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-video-player.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.video-player.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
