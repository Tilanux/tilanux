# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-preview VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxFiles REQUIRED)
find_package(TilanuxPdf REQUIRED)

find_package(PkgConfig REQUIRED)
pkg_check_modules(Png REQUIRED IMPORTED_TARGET libpng)

add_library(preview-core STATIC
    src/ImageSequence.cpp
    src/PdfDocument.cpp
    src/PdfWorker.cpp
    src/PreviewSettings.cpp
    src/Rotation.cpp
    src/TurnSaver.cpp
)
target_include_directories(preview-core PUBLIC src)
find_package(Threads REQUIRED)
target_link_libraries(preview-core PUBLIC Tilanux::UI Tilanux::Pdf Threads::Threads PRIVATE PkgConfig::Png)

# The glyphs, built in.
file(GLOB PREVIEW_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(PREVIEW_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" PREVIEW_ICON_LIST "${PREVIEW_ICONS}")
add_custom_command(OUTPUT ${PREVIEW_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${PREVIEW_EMBEDDED}
            -DFILES=${PREVIEW_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${PREVIEW_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(preview-ui STATIC
    src/Application.cpp
    src/views/Cards.cpp
    src/views/ImagePage.cpp
    src/views/PasswordDialog.cpp
    src/views/PdfPage.cpp
    src/views/PdfView.cpp
    src/views/Previewmenus.cpp
    src/views/Previewroot.cpp
    src/views/PreviewWindow.cpp
    src/views/ShortcutsDialog.cpp
    src/views/Sidebar.cpp
    src/views/WelcomePage.cpp
    ${PREVIEW_EMBEDDED}
)
target_include_directories(preview-ui PUBLIC src src/views)
target_link_libraries(preview-ui PUBLIC preview-core Tilanux::UI Tilanux::Files)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE PREVIEW_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE preview-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-preview SOURCES src DESKTOP_FILES tilanux-preview.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-preview.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.preview.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
