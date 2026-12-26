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

# Requirement 6.6: the chooser, the previews and the desktop surface with the
# Files browser absent. The resident process's composition runs on a private
# bus without service directories, where org.freedesktop.FileManager1 has no
# owner and cannot be activated.
add_executable(filepresentation-without-browser-tests WithoutBrowserTest.cpp)
target_link_libraries(filepresentation-without-browser-tests PRIVATE fp-services GTest::gtest)
add_test(NAME filepresentation-without-browser
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:filepresentation-without-browser-tests>)

# The same requirement by construction: that suite and every library of this
# component it links compile only this component's sources, so it builds
# where the Files component is absent (file-presentation builds before
# filemanager and does not build-depend on it).
foreach(target filepresentation fp-services filepresentation-without-browser-tests)
    get_target_property(sources ${target} SOURCES)
    get_target_property(directory ${target} SOURCE_DIR)
    foreach(source IN LISTS sources)
        cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${directory}" NORMALIZE OUTPUT_VARIABLE path)
        cmake_path(IS_PREFIX PROJECT_SOURCE_DIR "${path}" NORMALIZE inside)
        if(NOT inside)
            message(FATAL_ERROR "${target} compiles ${path}, outside ${PROJECT_SOURCE_DIR}: "
                                "file presentation must build without the Files component")
        endif()
    endforeach()
endforeach()

# The listing benchmark: a folder listed and sorted, timed.
add_executable(fmbench FMBench.cpp)
target_include_directories(fmbench PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(fmbench PRIVATE filepresentation)
