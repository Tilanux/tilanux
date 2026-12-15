# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_library(tilanux-graphics SHARED
    ui/Geometry.cpp ui/ImageFormats.cpp ui/GifDecoder.cpp ui/ImageInfo.cpp ui/JxlDecoder.cpp ui/JxlLibrary.cpp)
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
install(FILES ui/Geometry.h ui/ImageInfo.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-graphics/ui)

# Compile drawing without UI headers. The host links these objects with
# its private Skia once, keeping GL state and Skia's caches in one DSO.
add_library(tilanux-rendering OBJECT
    gpu/EGLContext.cpp gpu/GLInterface.cpp gpu/ProgramCache.cpp gpu/Texture.cpp
    ui/Bitmap.cpp ui/BitmapPainter.cpp ui/Canvas2d.cpp ui/ColorProfile.cpp
    ui/DmaBufImage.cpp ui/EmbeddedGPU.cpp ui/FastBlurEffect.cpp
    ui/Image.cpp ui/ImageDecoder.cpp ui/MaskedLayer.cpp ui/MultiEffectBlur.cpp
    ui/Painter.cpp ui/Path.cpp ui/RasterImage.cpp ui/RoundedPath.cpp
    ui/RoundedShape.cpp ui/SmoothRectangle.cpp ui/Svg.cpp)
set_target_properties(tilanux-rendering PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(tilanux-rendering PRIVATE Tilanux::CoreGraphics skia
    PkgConfig::ImageCodecs PkgConfig::WaylandClient)

# The glyph icons and the runtime shaders, built in so they need no install
# location.
file(GLOB TILANUX_UI_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/data/icons/*.svg
    ${PROJECT_SOURCE_DIR}/data/shaders/*.sksl)
set(TILANUX_UI_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedFiles.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" TILANUX_UI_ICON_LIST "${TILANUX_UI_ICONS}")
add_custom_command(OUTPUT ${TILANUX_UI_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${TILANUX_UI_EMBEDDED}
            -DFILES=${TILANUX_UI_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    DEPENDS ${TILANUX_UI_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    VERBATIM)
target_sources(tilanux-rendering PRIVATE ${TILANUX_UI_EMBEDDED})
