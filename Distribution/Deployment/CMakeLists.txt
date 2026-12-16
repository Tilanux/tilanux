# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
cmake_minimum_required(VERSION 3.22)
project(TilanuxDeployment LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wconversion -Werror)
add_library(deployment STATIC Layout.cpp Storage.cpp Release.cpp Deployment.cpp)
target_link_libraries(deployment PUBLIC crypto json-c blkid)
add_executable(tilanux-deploy Main.cpp)
target_link_libraries(tilanux-deploy PRIVATE deployment)
# Builder only. No media creation tool is installed on either root.
add_executable(tilanux-media Media.cpp)
target_link_libraries(tilanux-media PRIVATE deployment)
add_executable(tilanux-root Root.cpp Storage.cpp)
target_link_libraries(tilanux-root PRIVATE crypto blkid)
install(TARGETS tilanux-deploy RUNTIME DESTINATION lib/tilanux)
include(CTest)
if(BUILD_TESTING)
    add_executable(layout-test tests/LayoutTest.cpp)
    target_link_libraries(layout-test PRIVATE deployment)
    add_test(NAME recovery-layout COMMAND layout-test)
    add_executable(table-test tests/TableTest.cpp ../Recovery/Table.cpp)
    target_include_directories(table-test PRIVATE . ../Installer ../Recovery)
    target_link_libraries(table-test PRIVATE deployment fdisk)
    add_test(NAME recovery-gpt COMMAND table-test)
endif()

add_executable(tilanux-installer-service
    ../Recovery/Service.cpp
    ../Recovery/Administrator.cpp
    ../Recovery/Acquire.cpp
    ../Recovery/Table.cpp
    ../Recovery/StoragePlan.cpp)
target_include_directories(tilanux-installer-service PRIVATE . ../Installer)
target_link_libraries(tilanux-installer-service PRIVATE deployment fdisk systemd curl pam)
