# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-text-editor VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc)
# PCRE2 runs regular-expression find.
pkg_check_modules(PCRE2 REQUIRED IMPORTED_TARGET libpcre2-8)

add_library(editor-core STATIC
    src/Document.cpp
    src/Fileoptions.cpp
    src/RecentFiles.cpp
    src/RegExp.cpp
    src/Searcher.cpp
    src/Syntax.cpp
    src/TextBuffer.cpp
    src/Textcodec.cpp
    src/UndoStack.cpp
    src/Unicode.cpp
)
target_include_directories(editor-core PUBLIC src)
target_link_libraries(editor-core PUBLIC Tilanux::Foundation PRIVATE Tilanux::LaunchServices PkgConfig::ICU PkgConfig::PCRE2)

add_library(editor-ui STATIC
    src/Application.cpp
    src/CodeLayout.cpp
    src/Colors.cpp
    src/Dialogs.cpp
    src/EditorPage.cpp
    src/EditorSettings.cpp
    src/EditorView.cpp
    src/EditorWindow.cpp
    src/Pagebars.cpp
    src/SyntaxTheme.cpp
)
target_include_directories(editor-ui PUBLIC src)
target_link_libraries(editor-ui PUBLIC editor-core Tilanux::UI PRIVATE PkgConfig::ICU)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE TEXT_EDITOR_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE editor-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-text-editor SOURCES src DESKTOP_FILES tilanux-text-editor.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-text-editor.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.text-editor.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
