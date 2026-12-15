# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_library(tilanux-graphics SHARED
    ui/geometry.cpp ui/image_formats.cpp ui/gif_decoder.cpp ui/image_info.cpp ui/jxl_library.cpp)
add_library(Tilanux::CoreGraphics ALIAS tilanux-graphics)
set_target_properties(tilanux-graphics PROPERTIES VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR} EXPORT_NAME CoreGraphics)
target_include_directories(tilanux-graphics PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-graphics>
    PRIVATE ${Jxl_INCLUDE_DIRS})
target_compile_definitions(tilanux-graphics PRIVATE
    TILANUX_JXL_LIBRARY="${TILANUX_jxl_SONAME}"
    TILANUX_JXL_THREADS_LIBRARY="${TILANUX_jxl_threads_SONAME}")
target_link_libraries(tilanux-graphics PUBLIC Tilanux::Foundation
    PRIVATE PkgConfig::ImageCodecs ${CMAKE_DL_LIBS})
target_link_options(tilanux-graphics PRIVATE
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/../tilanux-ui.map -Wl,-z,defs)
install(TARGETS tilanux-graphics EXPORT TilanuxUITargets LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES ui/geometry.h ui/image_info.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-graphics/ui)
