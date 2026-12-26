# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest REQUIRED)
include(GoogleTest)
# The tests' libarchive and libsystemd come through pkg-config; found here so
# the suite does not lean on the component's own ICU lookup.
find_package(PkgConfig REQUIRED)

find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session REQUIRED)
find_program(FILE_OPERATIONS_DAEMON tilanux-filemanager-daemon
    PATHS ${CMAKE_INSTALL_FULL_LIBEXECDIR} REQUIRED)
pkg_check_modules(LibArchive REQUIRED IMPORTED_TARGET libarchive)
pkg_check_modules(FilePresentationTestSystemd REQUIRED IMPORTED_TARGET libsystemd)

# The models, the chooser and Quick Look on a headless application, on a bus
# of their own.
add_executable(filepresentation-tests TestMain.cpp ChooserTest.cpp PreviewTest.cpp PlacesTest.cpp
    LauncherTest.cpp PositionerTest.cpp DSStoreTest.cpp)
target_include_directories(filepresentation-tests PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/../FileServices/tests)
target_link_libraries(filepresentation-tests PRIVATE fp-services GTest::gtest
    PkgConfig::FilePresentationTestSystemd PkgConfig::LibArchive)
target_compile_definitions(filepresentation-tests PRIVATE
    FILEMANAGER_DAEMON="${FILE_OPERATIONS_DAEMON}")
add_test(NAME filepresentation
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:filepresentation-tests>)

# The listing benchmark: a folder listed and sorted, timed.
add_executable(fmbench FMBench.cpp)
target_include_directories(fmbench PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fmbench PRIVATE filepresentation)
