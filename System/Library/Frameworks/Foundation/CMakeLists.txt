# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(TilanuxFoundation VERSION 1.0 LANGUAGES CXX)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)
pkg_check_modules(Icu REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

add_subdirectory(base)
add_subdirectory(LaunchServices)
target_compile_features(tilanux-foundation PUBLIC cxx_std_20)
set(config ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxFoundation)
install(EXPORT TilanuxFoundationTargets NAMESPACE Tilanux:: DESTINATION ${config})
write_basic_package_version_file(TilanuxFoundationConfigVersion.cmake COMPATIBILITY SameMajorVersion)
install(DIRECTORY cmake/ DESTINATION ${config})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/TilanuxFoundationConfigVersion.cmake DESTINATION ${config})

option(BUILD_TESTING "Build standalone Foundation tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    add_executable(loop-lifetime Tests/LoopLifetime.cpp)
    target_link_libraries(loop-lifetime PRIVATE Tilanux::Foundation)
    add_test(NAME Foundation.Lifetime COMMAND loop-lifetime)
    set_tests_properties(Foundation.Lifetime PROPERTIES TIMEOUT 5
        ENVIRONMENT "DISPLAY=;WAYLAND_DISPLAY=;DBUS_SESSION_BUS_ADDRESS=")
endif()
