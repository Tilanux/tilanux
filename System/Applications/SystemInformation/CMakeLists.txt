# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(tilanux-system-information LANGUAGES CXX)
include(GNUInstallDirs)
find_package(TilanuxSystem REQUIRED)
find_package(TilanuxUI REQUIRED)
add_executable(tilanux-system-information Main.cpp Summary.cpp)
target_link_libraries(tilanux-system-information PRIVATE Tilanux::System Tilanux::UI)
install(TARGETS tilanux-system-information RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES tilanux-system-information.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

option(BUILD_TESTING "Build summary layout tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    find_package(GTest REQUIRED)
    add_executable(summary-test SummaryTest.cpp Summary.cpp)
    target_link_libraries(summary-test PRIVATE Tilanux::System Tilanux::UI GTest::gtest)
    add_test(NAME system-information COMMAND summary-test)
endif()
