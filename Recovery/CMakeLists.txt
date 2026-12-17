# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
cmake_minimum_required(VERSION 3.22)
project(tilanux-recovery-shell VERSION 1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(GNUInstallDirs)
find_package(PkgConfig REQUIRED)
find_package(TilanuxUI REQUIRED)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager upower udisks)
find_package(CURL REQUIRED)
set(TILANUX_ENABLE_XWAYLAND OFF)
set(BUILD_TESTING OFF)
add_subdirectory(../System/Library/CoreServices/WindowServer WindowServer EXCLUDE_FROM_ALL)
add_subdirectory(../System/Library/Frameworks/Terminal Terminal)
add_executable(tilanux-recovery-shell RecoveryShell/Main.cpp Recovery/Utilities.cpp)
target_include_directories(tilanux-recovery-shell PRIVATE .)
target_link_libraries(tilanux-recovery-shell PRIVATE tilanux-window-server tilanux-status-items
    terminal-display Tilanux::UDisksClient CURL::libcurl)
install(TARGETS tilanux-recovery-shell RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES ../System/Library/Resources/Wallpapers/sources/default.jpg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/tilanux/recovery)
install(DIRECTORY Services/ DESTINATION lib)
