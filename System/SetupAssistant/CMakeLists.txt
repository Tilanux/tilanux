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
# account. The native Setup Assistant GUI application that this component will
# also host is added by a later task; only the state primitive, its tooling,
# the setup user and the scoped Polkit rules live here now.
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

# The Setup Assistant application, a static library so its tests link what
# the executable runs.
add_library(setup-assistant-application STATIC
    src/SetupWorkflow.cpp
    src/SetupWorkflow.h
)
target_include_directories(setup-assistant-application PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

# The setup user's privilege boundary (data/60-tilanux-setup.rules). The
# tilanux-setup system account itself is created by the package's postinst.
install(FILES data/60-tilanux-setup.rules
    DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/rules.d)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
