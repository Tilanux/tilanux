# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_library(tilanux-launch SHARED
    base/application_bundle.cpp
    base/application_registry.cpp
    base/app_launcher.cpp
    base/desktop_entry.cpp
    base/mime_apps.cpp
    base/mime_database.cpp
    base/mime_detection.cpp
)
add_library(Tilanux::LaunchServices ALIAS tilanux-launch)
set_target_properties(tilanux-launch PROPERTIES EXPORT_NAME LaunchServices
    VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})
target_link_libraries(tilanux-launch PUBLIC Tilanux::Foundation PRIVATE PkgConfig::Icu)
target_include_directories(tilanux-launch PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-launch>)
install(TARGETS tilanux-launch EXPORT TilanuxFoundationTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES
    base/application_bundle.h
    base/application_registry.h
    base/app_launcher.h
    base/desktop_entry.h
    base/mime_apps.h
    base/mime_database.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-launch/base)
