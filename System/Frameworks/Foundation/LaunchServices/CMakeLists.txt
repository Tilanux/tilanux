# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_library(tilanux-launch SHARED
    base/ApplicationBundle.cpp
    base/ApplicationRegistry.cpp
    base/AppLauncher.cpp
    base/DesktopEntry.cpp
    base/MimeApps.cpp
    base/MimeDatabase.cpp
    base/MimeDetection.cpp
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
    base/ApplicationBundle.h
    base/ApplicationRegistry.h
    base/AppLauncher.h
    base/DesktopEntry.h
    base/MimeApps.h
    base/MimeDatabase.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-launch/base)
