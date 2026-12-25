# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(filemanager LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxSystem REQUIRED)
find_package(TilanuxFiles REQUIRED)
# The shared file-presentation library: listing, the folder model,
# thumbnails, file operations and the shared file-browsing views and dialogs.
find_package(TilanuxFilePresentation REQUIRED)

# The browser window, its navigation (sidebar, path bar, tabs), its folder
# views. A static library so the executable and its tests share them. The
# shared listing and model logic comes from Tilanux::FilePresentation; the
# browser never duplicates it.
add_library(fm-browser STATIC
    src/views/FolderWindow.cpp
    src/views/FolderPage.cpp
    src/views/FolderGridView.cpp
    src/views/Sidebar.cpp
    src/dialogs/ServerDialogs.cpp
)
target_include_directories(fm-browser PUBLIC src)
target_link_libraries(fm-browser PUBLIC Tilanux::FilePresentation Tilanux::UI Tilanux::Files)

# The executable hosts the browser windows and the org.tilanux.FileManager /
# org.freedesktop.FileManager1 "open this folder" services.
add_executable(tilanux-filemanager
    src/app/Application.cpp
    src/app/Main.cpp
)
target_link_libraries(tilanux-filemanager PRIVATE fm-browser Tilanux::System)
install(TARGETS tilanux-filemanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

configure_file(data/org.tilanux.FileManager1.service.in org.tilanux.FileManager1.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileManager1.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

tilanux_add_translations(tilanux-filemanager SOURCES src
                          DESKTOP_FILES data/tilanux-filemanager.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-filemanager.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES data/org.tilanux.files.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
