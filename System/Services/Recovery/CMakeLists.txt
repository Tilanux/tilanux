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
find_package(TilanuxSetupState REQUIRED)

# The recovery state, the storage layout check, the Timeshift and GRUB
# drivers and the APT transaction hook, linked by the command and by its
# tests. Not installed.
add_library(recovery-protection STATIC
    src/AptHookPayload.cpp
    src/AtomicFile.cpp
    src/BootEntryCheck.cpp
    src/BootloaderReinstallation.cpp
    src/BtrfsFileSystem.cpp
    src/CommandRunner.cpp
    src/DpkgStatus.cpp
    src/GrubMenu.cpp
    src/RecoveryConfiguration.cpp
    src/RecoveryLock.cpp
    src/RecoveryStatus.cpp
    src/Restoration.cpp
    src/RootFreeSpace.cpp
    src/ScopedMount.cpp
    src/SnapshotMenu.cpp
    src/SnapshotPolicy.cpp
    src/SystemLayout.cpp
    src/TextFile.cpp
    src/Timeshift.cpp
    src/TransactionHook.cpp
    src/TransactionTarget.cpp
    src/UnprotectedOverride.cpp
)
target_include_directories(recovery-protection PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(recovery-protection
    PUBLIC Tilanux::Foundation
    PRIVATE Tilanux::SetupState
)

# tilanux-recovery: the administrator's command (enable, disable, status,
# restore) and APT's pre-transaction hook (snapshot).
add_executable(tilanux-recovery src/Tool.cpp)
target_link_libraries(tilanux-recovery PRIVATE recovery-protection)
install(TARGETS tilanux-recovery RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The APT configuration that runs the hook, naming the installed command.
configure_file(data/50tilanux-recovery.in ${CMAKE_CURRENT_BINARY_DIR}/50tilanux-recovery @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/50tilanux-recovery
    DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/apt/apt.conf.d)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
