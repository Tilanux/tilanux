# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(tilanux-system-information LANGUAGES CXX)
include(GNUInstallDirs)
find_package(TilanuxSystem REQUIRED)
find_package(TilanuxUI REQUIRED)
add_executable(tilanux-system-information Main.cpp)
target_link_libraries(tilanux-system-information PRIVATE Tilanux::System Tilanux::UI)
install(TARGETS tilanux-system-information RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES tilanux-system-information.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
