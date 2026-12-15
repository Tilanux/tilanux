# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(GTest REQUIRED)
include(GoogleTest)

find_program(DBUS_RUN_SESSION_EXECUTABLE dbus-run-session REQUIRED)
find_program(FILE_OPERATIONS_DAEMON tilanux-filemanager-daemon
    PATHS ${CMAKE_INSTALL_FULL_LIBEXECDIR} REQUIRED)
pkg_check_modules(LibArchive REQUIRED IMPORTED_TARGET libarchive)

add_executable(filemanager-capture capture.cpp)
target_link_libraries(filemanager-capture PRIVATE fm-ui)

# The models and the UI on a headless application, on a bus of their own.
add_executable(filemanager-tests testmain.cpp chooser_test.cpp foldermodel_test.cpp places_test.cpp preview_test.cpp
    launcher_test.cpp positioner_test.cpp shortcut_test.cpp header_test.cpp gridcolumns_test.cpp
    previewclient_test.cpp drop_test.cpp dsstore_test.cpp diskimagewindow_test.cpp)
pkg_check_modules(FilemanagerTestSystemd REQUIRED IMPORTED_TARGET libsystemd)
target_link_libraries(filemanager-tests PRIVATE fm-ui GTest::gtest PkgConfig::FilemanagerTestSystemd PkgConfig::LibArchive)
target_compile_definitions(filemanager-tests PRIVATE
    FILEMANAGER_DAEMON="${FILE_OPERATIONS_DAEMON}")
add_test(NAME filemanager
         COMMAND ${DBUS_RUN_SESSION_EXECUTABLE} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/dbus-session.conf
                 -- $<TARGET_FILE:filemanager-tests>)

# The listing benchmark: a folder listed and sorted, timed.
add_executable(fmbench fmbench.cpp)
target_link_libraries(fmbench PRIVATE fm-core)

# The views' benchmark: scrolling and selecting in a headless window, timed.
add_executable(viewbench viewbench.cpp)
target_link_libraries(viewbench PRIVATE fm-ui)
