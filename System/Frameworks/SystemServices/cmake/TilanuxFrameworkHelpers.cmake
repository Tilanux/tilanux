# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

include(CMakePackageConfigHelpers)

# Headers are included as <tilanux/<module>/...>: installed under
# ${CMAKE_INSTALL_INCLUDEDIR}/tilanux/<module>, and in the build tree through
# a link from include/tilanux/<module> to the module's source directory.
set(TILANUX_FRAMEWORK_INCLUDE_DIR ${PROJECT_BINARY_DIR}/include)

# tilanux_framework_add_library(<library> TARGET <Target> MODULE <module> EXPORT <set>
#     SOURCES ... [HEADERS ...] [PUBLIC_LIBRARIES ...] [PRIVATE_LIBRARIES ...])
# builds lib<library> as Tilanux::<Target> into the export set <set>.
# HEADERS are the public ones, relative to the current source directory.
function(tilanux_framework_add_library library)
    cmake_parse_arguments(arg "" "TARGET;MODULE;EXPORT" "SOURCES;HEADERS;PUBLIC_LIBRARIES;PRIVATE_LIBRARIES" ${ARGN})

    add_library(${library} SHARED ${arg_SOURCES} ${arg_HEADERS})
    add_library(Tilanux::${arg_TARGET} ALIAS ${library})

    set_target_properties(${library} PROPERTIES
        EXPORT_NAME ${arg_TARGET}
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        AUTOMOC OFF
        AUTORCC OFF
    )

    set(link ${TILANUX_FRAMEWORK_INCLUDE_DIR}/tilanux/${arg_MODULE})
    if(NOT EXISTS ${link})
        file(MAKE_DIRECTORY ${TILANUX_FRAMEWORK_INCLUDE_DIR}/tilanux)
        file(CREATE_LINK ${CMAKE_CURRENT_SOURCE_DIR} ${link} SYMBOLIC)
    endif()

    target_include_directories(${library}
        PUBLIC
            $<BUILD_INTERFACE:${TILANUX_FRAMEWORK_INCLUDE_DIR}>
            $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
        PRIVATE
            ${PROJECT_SOURCE_DIR}/Localization
    )
    target_link_libraries(${library}
        PUBLIC ${arg_PUBLIC_LIBRARIES}
        PRIVATE ${arg_PRIVATE_LIBRARIES}
    )

    install(TARGETS ${library} EXPORT ${arg_EXPORT}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    )
    foreach(header ${arg_HEADERS})
        get_filename_component(directory ${header} DIRECTORY)
        install(FILES ${header} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux/${arg_MODULE}/${directory})
    endforeach()
endfunction()

# tilanux_framework_export(<Package> <set>) installs the export set <set> into
# <Package>, and writes it into the build tree's package too.
function(tilanux_framework_export package set)
    install(EXPORT ${set}
        NAMESPACE Tilanux::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${package}
    )
    export(EXPORT ${set}
        NAMESPACE Tilanux::
        FILE ${PROJECT_BINARY_DIR}/cmake/${package}/${set}.cmake
    )
endfunction()

# tilanux_framework_add_package(<Package>) installs <Package>Config.cmake,
# configured from <Package>Config.cmake.in in the current source directory,
# with its version file. The build tree holds the same package in
# cmake/<Package>, for projects built against the framework before it is
# installed: <Package>_DIR=<build>/cmake/<Package>.
function(tilanux_framework_add_package package)
    set(directory ${PROJECT_BINARY_DIR}/cmake/${package})

    configure_package_config_file(${package}Config.cmake.in
        ${directory}/${package}Config.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${package}
    )
    write_basic_package_version_file(${directory}/${package}ConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        ${directory}/${package}Config.cmake
        ${directory}/${package}ConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${package}
    )
endfunction()
