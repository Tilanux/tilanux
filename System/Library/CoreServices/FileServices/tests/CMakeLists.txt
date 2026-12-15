# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(mountd-tests DiskImageTest.cpp MtpMonitorTest.cpp RemoteUrlTest.cpp)
target_link_libraries(mountd-tests PRIVATE mountd-core GTest::gtest_main)
target_compile_definitions(mountd-tests PRIVATE FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
gtest_discover_tests(mountd-tests)

add_executable(fileoperationsdaemon-tests FileoperationsdaemonTest.cpp)
target_link_libraries(fileoperationsdaemon-tests PRIVATE Tilanux::Foundation PkgConfig::LibArchive GTest::gtest_main)
target_compile_definitions(fileoperationsdaemon-tests PRIVATE
    FILEMANAGER_DAEMON="$<TARGET_FILE:tilanux-filemanager-daemon>")
add_dependencies(fileoperationsdaemon-tests tilanux-filemanager-daemon)
find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session REQUIRED)
# A bus without service directories, so the installed daemon cannot be
# activated before the build tree's owns the name.
add_test(NAME fileoperationsdaemon
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:fileoperationsdaemon-tests>)
