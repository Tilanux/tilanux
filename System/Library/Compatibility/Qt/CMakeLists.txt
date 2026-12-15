# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

# C is needed for the generated Wayland protocol marshalling.
project(tilanux-qt-plugins LANGUAGES C CXX)

include(CTest)

add_subdirectory(scrolling)
add_subdirectory(platformtheme)
add_subdirectory(imageformat)
