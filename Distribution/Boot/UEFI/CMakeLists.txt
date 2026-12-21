# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
cmake_minimum_required(VERSION 3.22)
project(TilanuxBoot LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wconversion -Werror)
set(deployment "${CMAKE_CURRENT_SOURCE_DIR}/../../RecoveryDeployment")
set(releases "${CMAKE_CURRENT_SOURCE_DIR}/../../Releases/native")
add_subdirectory("${deployment}/Storage" storage)
add_executable(tilanux-boot Maintenance.cpp Boot.cpp Trust.cpp ${releases}/Files.cpp
    ${deployment}/Image.cpp ${deployment}/Deploy.cpp ${deployment}/Maintenance.cpp)
target_include_directories(tilanux-boot PRIVATE . ${deployment} ${releases})
target_link_libraries(tilanux-boot PRIVATE tilanux-storage crypto)
install(TARGETS tilanux-boot RUNTIME DESTINATION libexec)
