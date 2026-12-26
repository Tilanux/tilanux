# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)

project(SetupAssistant
    VERSION 1.0
    DESCRIPTION "Tilanux first-boot Setup Assistant"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
option(BUILD_TESTING "Build the test suite" OFF)
include(CTest)

# ---------------------------------------------------------------------------
# The setup-state facility. A small library over the root-owned file
# /var/lib/tilanux/setup-pending, whose presence is the single signal that
# first-boot setup is pending. The installation service sets it on the target
# through the tilanux-setup-state helper; the display manager clears it (by
# linking Tilanux::SetupState or running the helper) after verifying a usable
# account.
# ---------------------------------------------------------------------------
add_library(tilanux-setupstate SHARED
    SetupState/SetupState.cpp
)
add_library(Tilanux::SetupState ALIAS tilanux-setupstate)
set_target_properties(tilanux-setupstate PROPERTIES
    EXPORT_NAME SetupState
    OUTPUT_NAME tilanux-setupstate
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)
target_include_directories(tilanux-setupstate PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/SetupState>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-setupstate>
)

# tilanux-setup-state: the root-run helper the installer invokes to set the
# state on the target, and that the display manager may call to clear it.
add_executable(tilanux-setup-state SetupState/Tool.cpp)
target_link_libraries(tilanux-setup-state PRIVATE Tilanux::SetupState)
install(TARGETS tilanux-setup-state RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Install and export the library so the display manager can link it.
install(TARGETS tilanux-setupstate EXPORT SetupStateTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(FILES SetupState/SetupState.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-setupstate)
install(EXPORT SetupStateTargets
    NAMESPACE Tilanux::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxSetupState)
configure_package_config_file(TilanuxSetupStateConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxSetupStateConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxSetupState)
write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxSetupStateConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxSetupStateConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxSetupStateConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxSetupState)

# The offered-language catalog (data/offered-languages) and its strict,
# header-only reader. The assistant offers these languages; the image builder
# runs tilanux-setup-languages to generate exactly their locales in the
# system payload.
add_library(tilanux-offered-languages INTERFACE)
target_include_directories(tilanux-offered-languages INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/OfferedLanguages)
add_executable(tilanux-setup-languages OfferedLanguages/Tool.cpp)
target_link_libraries(tilanux-setup-languages PRIVATE tilanux-offered-languages)
install(TARGETS tilanux-setup-languages RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES data/offered-languages
    DESTINATION ${CMAKE_INSTALL_DATADIR}/tilanux-setup-assistant)

# ---------------------------------------------------------------------------
# tilanux-setup-assistant: the native first-boot Setup Assistant, run by the
# setup user in the Setup session. Each step applies its configuration
# through the shared system configuration clients. A static library holds
# the application, so its tests link what the executable runs.
# ---------------------------------------------------------------------------
find_package(TilanuxUI REQUIRED)
find_package(TilanuxClients REQUIRED
    COMPONENTS accounts appearance hostname locale networkmanager timedate)

add_library(setup-assistant-application STATIC
    src/FirstAccount.cpp
    src/FirstAccount.h
    src/PasswordBuffer.cpp
    src/PasswordBuffer.h
    src/Preselection.cpp
    src/Preselection.h
    src/SessionHandoffClient.cpp
    src/SessionHandoffClient.h
    src/SetupAssistantWindow.cpp
    src/SetupAssistantWindow.h
    src/SetupCompletion.cpp
    src/SetupCompletion.h
    src/SetupProgress.cpp
    src/SetupProgress.h
    src/SetupWorkflow.cpp
    src/SetupWorkflow.h
    src/WelcomeView.cpp
    src/WelcomeView.h
    src/pages/AccountPage.cpp
    src/pages/AppearancePage.cpp
    src/pages/DateTimePage.cpp
    src/pages/FinalPage.cpp
    src/pages/LanguagePage.cpp
    src/pages/NetworkPage.cpp
    src/pages/Pages.h
    src/pages/RegionPage.cpp
)
target_include_directories(setup-assistant-application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(setup-assistant-application PUBLIC
    tilanux-offered-languages
    Tilanux::SetupState
    Tilanux::UI
    Tilanux::AccountsClient
    Tilanux::AppearanceClient
    Tilanux::HostnameClient
    Tilanux::LocaleClient
    Tilanux::NetworkManagerClient
    Tilanux::TimeDateClient
)

add_executable(tilanux-setup-assistant src/Main.cpp)
target_compile_definitions(tilanux-setup-assistant PRIVATE SETUP_ASSISTANT_VERSION="${PROJECT_VERSION}")
target_link_libraries(tilanux-setup-assistant PRIVATE setup-assistant-application)
install(TARGETS tilanux-setup-assistant RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The gettext domain tilanux-setup-assistant (po/), and the desktop entry
# that names the application id the Setup shell hosts.
tilanux_add_translations(tilanux-setup-assistant SOURCES src
                          DESKTOP_FILES data/tilanux-setup-assistant.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-setup-assistant.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The setup user's privilege boundary (data/60-tilanux-setup.rules). The
# tilanux-setup system account itself is created by the package's postinst.
install(FILES data/60-tilanux-setup.rules
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/rules.d)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
