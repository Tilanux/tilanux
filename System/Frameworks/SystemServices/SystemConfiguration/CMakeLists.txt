# Clients of system services, grouped in one directory per domain, each
# client one library linking only the toolkit's base library. They form
# the TilanuxClients package; a consumer asks for a client by its name:
#   find_package(TilanuxClients REQUIRED COMPONENTS appearance)
#   target_link_libraries(app PRIVATE Tilanux::AppearanceClient)

find_package(TilanuxFoundation REQUIRED)

set(TILANUX_FRAMEWORK_CLIENTS "all" CACHE STRING
    "The domain directories to build: all, or a list of their names")

# tilanux_add_client(<name> TARGET <Target> SOURCES ... HEADERS ...
#     [LIBRARIES ...] [PRIVATE_LIBRARIES ...])
# builds libtilanux-<name>-client as Tilanux::<Target>, its headers included
# as <tilanux/<name>/...>. LIBRARIES are public; PRIVATE_LIBRARIES are an
# implementation detail the public headers do not expose.
function(tilanux_add_client name)
    cmake_parse_arguments(arg "" "TARGET" "SOURCES;HEADERS;LIBRARIES;PRIVATE_LIBRARIES" ${ARGN})
    tilanux_framework_add_library(tilanux-${name}-client
        TARGET ${arg_TARGET}
        MODULE ${name}
        EXPORT TilanuxClient${name}Targets
        SOURCES ${arg_SOURCES}
        HEADERS ${arg_HEADERS}
        PUBLIC_LIBRARIES Tilanux::Foundation ${arg_LIBRARIES}
        PRIVATE_LIBRARIES ${arg_PRIVATE_LIBRARIES}
    )
    tilanux_framework_export(TilanuxClients TilanuxClient${name}Targets)
endfunction()

file(GLOB client_directories LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/*)
foreach(directory ${client_directories})
    get_filename_component(name ${directory} NAME)
    if(NOT EXISTS ${directory}/CMakeLists.txt)
        continue()
    endif()
    if(TILANUX_FRAMEWORK_CLIENTS STREQUAL "all" OR name IN_LIST TILANUX_FRAMEWORK_CLIENTS)
        add_subdirectory(${name})
    endif()
endforeach()

tilanux_framework_add_package(TilanuxClients)
