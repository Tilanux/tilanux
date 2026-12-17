# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(TilanuxFramework
    VERSION 2.1
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

list(APPEND CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR}/cmake)

include(GNUInstallDirs)
include(CTest)
include(TilanuxFrameworkHelpers)

add_subdirectory(SystemConfiguration)
add_subdirectory(CoreServices)
add_subdirectory(DocumentServices/Files)
add_subdirectory(DocumentServices/PDF)

tilanux_add_translations(tilanux-framework SOURCES SystemConfiguration common DocumentServices/Files CoreServices)
