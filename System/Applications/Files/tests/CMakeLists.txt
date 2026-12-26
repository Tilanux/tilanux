# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest REQUIRED)
include(GoogleTest)
# The tests' libarchive and libsystemd come through pkg-config; the browser's
# own build uses no pkg-config module, so the tests find it themselves.
find_package(PkgConfig REQUIRED)

find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session REQUIRED)
find_program(FILE_OPERATIONS_DAEMON tilanux-filemanager-daemon
    PATHS ${CMAKE_INSTALL_FULL_LIBEXECDIR} REQUIRED)
pkg_check_modules(LibArchive REQUIRED IMPORTED_TARGET libarchive)

# The desktop file surface lives in tilanux-file-presentation; the benches and
# the drag and shortcut tests exercise it from its sources in the sibling
# component, against the same shared library the browser links.
set(FILE_PRESENTATION_SRC ${PROJECT_SOURCE_DIR}/../../Services/FilePresentation/src)
add_library(fm-desktop-fixtures STATIC
    ${FILE_PRESENTATION_SRC}/desktop/DesktopGridView.cpp
    ${FILE_PRESENTATION_SRC}/desktop/DesktopSurface.cpp
    ${FILE_PRESENTATION_SRC}/desktop/DesktopWindow.cpp
)
target_include_directories(fm-desktop-fixtures PUBLIC ${FILE_PRESENTATION_SRC})
target_link_libraries(fm-desktop-fixtures PUBLIC fm-browser Tilanux::FilePresentation)

add_executable(filemanager-capture Capture.cpp)
target_link_libraries(filemanager-capture PRIVATE fm-desktop-fixtures)

# The browser models and views on a headless application, on a bus of their own.
add_executable(filemanager-tests TestMain.cpp FolderModelTest.cpp GridColumnsTest.cpp HeaderTest.cpp
    PreviewClientTest.cpp DropTest.cpp DiskImageWindowTest.cpp ShortcutTest.cpp)
target_include_directories(filemanager-tests PRIVATE ${PROJECT_SOURCE_DIR}/../../Services/FileServices/tests)
pkg_check_modules(FilemanagerTestSystemd REQUIRED IMPORTED_TARGET libsystemd)
target_link_libraries(filemanager-tests PRIVATE fm-desktop-fixtures GTest::gtest
    PkgConfig::FilemanagerTestSystemd PkgConfig::LibArchive)
target_compile_definitions(filemanager-tests PRIVATE
    FILEMANAGER_DAEMON="${FILE_OPERATIONS_DAEMON}")
add_test(NAME filemanager
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:filemanager-tests>)

# The views' benchmark: scrolling and selecting in a headless window, timed.
add_executable(viewbench ViewBench.cpp)
target_link_libraries(viewbench PRIVATE fm-desktop-fixtures)
