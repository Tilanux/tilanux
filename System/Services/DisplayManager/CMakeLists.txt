# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)

project(tilanux-dm
    VERSION 1.0
    DESCRIPTION "Tilanux display manager"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
option(BUILD_TESTING "Build the test suite" OFF)
include(CTest)

find_package(TilanuxFoundation REQUIRED)
# The setup state the daemon checks and, after CompleteSetup, removes.
find_package(TilanuxSetupState REQUIRED)
find_library(PAM_LIBRARY pam)
if(NOT PAM_LIBRARY)
    message(FATAL_ERROR "tilanux-dm needs libpam")
endif()

set(DM_HELPER_PATH ${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-dm-helper)
set(DM_SESSION_WRAPPER ${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-dm-session)

add_library(tilanux-dm-ipc STATIC ipc/Wire.cpp)
target_link_libraries(tilanux-dm-ipc PUBLIC Tilanux::Foundation)

add_executable(tilanux-dm
    daemon/Backgrounds.cpp
    daemon/Config.cpp
    daemon/Daemon.cpp
    daemon/GreeterServer.cpp
    daemon/HelperProcess.cpp
    daemon/Main.cpp
    daemon/Sessions.cpp
    daemon/State.cpp
    daemon/Terminal.cpp
    daemon/UsableAccounts.cpp
)
target_compile_definitions(tilanux-dm PRIVATE
    DM_HELPER_PATH="${DM_HELPER_PATH}"
    DM_SESSION_WRAPPER="${DM_SESSION_WRAPPER}"
)
target_link_libraries(tilanux-dm PRIVATE tilanux-dm-ipc Tilanux::SetupState)

# No event loop and no threads: PAM modules and the session's fork run here.
add_executable(tilanux-dm-helper helper/Main.cpp)
target_link_libraries(tilanux-dm-helper PRIVATE tilanux-dm-ipc ${PAM_LIBRARY})

install(TARGETS tilanux-dm DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS tilanux-dm-helper DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(PROGRAMS data/tilanux-dm-session DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES data/tilanux-dm.service DESTINATION /usr/lib/systemd/system)
install(FILES data/tilanux-dm.pam DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d
        RENAME tilanux-dm)
install(FILES data/tilanux-dm-greeter.pam DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d
        RENAME tilanux-dm-greeter)
install(FILES data/tilanux-dm-setup.pam DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d
        RENAME tilanux-dm-setup)
install(FILES data/org.tilanux.DisplayManager.conf
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
foreach(unit pipewire.socket pipewire.service pipewire-pulse.socket pipewire-pulse.service
        wireplumber.service filter-chain.service)
    install(FILES data/no-greeter-audio.conf
            DESTINATION /usr/lib/systemd/user/${unit}.d
            RENAME tilanux-dm.conf)
endforeach()

tilanux_add_translations(tilanux-dm SOURCES daemon helper)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
