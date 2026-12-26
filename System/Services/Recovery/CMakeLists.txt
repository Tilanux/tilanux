# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
cmake_minimum_required(VERSION 3.22)
project(Recovery
    VERSION 1.0
    DESCRIPTION "Tilanux recovery protection: same-disk Btrfs system rollback through Timeshift"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
option(BUILD_TESTING "Build the test suite" OFF)
include(CTest)

find_package(TilanuxFoundation REQUIRED)

# The recovery state, the storage layout check and the Timeshift and GRUB
# drivers, linked by the command and by its tests. Not installed.
add_library(recovery-protection STATIC
    src/AtomicFile.cpp
    src/CommandRunner.cpp
    src/RecoveryConfiguration.cpp
    src/RecoveryLock.cpp
    src/RecoveryStatus.cpp
    src/SnapshotMenu.cpp
    src/SystemLayout.cpp
    src/Timeshift.cpp
)
target_include_directories(recovery-protection PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(recovery-protection PUBLIC Tilanux::Foundation)

# tilanux-recovery: the administrator's command (enable, disable, status).
add_executable(tilanux-recovery src/Tool.cpp)
target_link_libraries(tilanux-recovery PRIVATE recovery-protection)
install(TARGETS tilanux-recovery RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
