# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest REQUIRED)
include(GoogleTest)

find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session REQUIRED)
find_program(FILE_OPERATIONS_DAEMON tilanux-filemanager-daemon
    PATHS ${CMAKE_INSTALL_FULL_LIBEXECDIR} REQUIRED)
pkg_check_modules(LibArchive REQUIRED IMPORTED_TARGET libarchive)

add_executable(filemanager-capture Capture.cpp)
target_link_libraries(filemanager-capture PRIVATE fm-ui)

# The models and the UI on a headless application, on a bus of their own.
add_executable(filemanager-tests TestMain.cpp ChooserTest.cpp FolderModelTest.cpp PlacesTest.cpp PreviewTest.cpp
    LauncherTest.cpp PositionerTest.cpp ShortcutTest.cpp HeaderTest.cpp GridcolumnsTest.cpp
    PreviewClientTest.cpp DropTest.cpp DsstoreTest.cpp DiskimagewindowTest.cpp)
target_include_directories(filemanager-tests PRIVATE ${PROJECT_SOURCE_DIR}/../../Library/CoreServices/FileServices/tests)
pkg_check_modules(FilemanagerTestSystemd REQUIRED IMPORTED_TARGET libsystemd)
target_link_libraries(filemanager-tests PRIVATE fm-ui GTest::gtest PkgConfig::FilemanagerTestSystemd PkgConfig::LibArchive)
target_compile_definitions(filemanager-tests PRIVATE
    FILEMANAGER_DAEMON="${FILE_OPERATIONS_DAEMON}")
add_test(NAME filemanager
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:filemanager-tests>)

# The listing benchmark: a folder listed and sorted, timed.
add_executable(fmbench Fmbench.cpp)
target_link_libraries(fmbench PRIVATE fm-core)

# The views' benchmark: scrolling and selecting in a headless window, timed.
add_executable(viewbench Viewbench.cpp)
target_link_libraries(viewbench PRIVATE fm-ui)
