# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
cmake_minimum_required(VERSION 3.22)
project(TilanuxDeployment LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wconversion -Werror)
add_library(deployment STATIC Storage.cpp Release.cpp Deployment.cpp)
target_link_libraries(deployment PUBLIC crypto json-c blkid)
add_executable(tilanux-deploy Main.cpp)
target_link_libraries(tilanux-deploy PRIVATE deployment)
# Builder only. No media creation tool is installed on either root.
add_executable(tilanux-media Media.cpp)
target_link_libraries(tilanux-media PRIVATE deployment)
add_executable(tilanux-root Root.cpp Storage.cpp)
target_link_libraries(tilanux-root PRIVATE crypto blkid)
install(TARGETS tilanux-deploy RUNTIME DESTINATION lib/tilanux)
