# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-installer VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)

add_subdirectory(common)
add_subdirectory(src)

tilanux_add_translations(tilanux-installer SOURCES src common)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
