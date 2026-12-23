# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-installer VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
# Account name, host name and password rules shared with the running
# system's account configuration.
find_package(TilanuxClients REQUIRED COMPONENTS accounts)

add_subdirectory(contracts)
add_subdirectory(service)
add_subdirectory(application)

# The OS wordmark the installer shows is not its own asset: it is the shared
# packaged /usr/share/tilanux/wordmark.png of tilanux-release, which the
# package depends on.

tilanux_add_translations(tilanux-installer SOURCES application contracts
                          DESKTOP_FILES data/tilanux-installer.desktop data/tilanux-installer-autostart.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-installer.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-installer-autostart.desktop
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/xdg/autostart
        RENAME tilanux-installer.desktop)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
