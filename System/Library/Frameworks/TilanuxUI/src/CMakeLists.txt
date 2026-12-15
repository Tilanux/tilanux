# Generated protocol marshalling; the sources live in the build tree.
set(TILANUX_PROTOCOL_DIR ${CMAKE_CURRENT_BINARY_DIR}/wayland-protocols)
file(MAKE_DIRECTORY ${TILANUX_PROTOCOL_DIR})

function(tilanux_wayland_protocol name xml)
    set(code ${TILANUX_PROTOCOL_DIR}/${name}-protocol.c)
    set(client ${TILANUX_PROTOCOL_DIR}/${name}-client-protocol.h)
    add_custom_command(OUTPUT ${code}
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${code}
        DEPENDS ${xml} VERBATIM)
    add_custom_command(OUTPUT ${client}
        COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${client}
        DEPENDS ${xml} VERBATIM)
    set(${name}_SOURCES ${code} ${client} PARENT_SCOPE)
endfunction()

tilanux_wayland_protocol(xdg-shell
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml)
tilanux_wayland_protocol(viewporter
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/viewporter/viewporter.xml)
tilanux_wayland_protocol(presentation-time
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/presentation-time/presentation-time.xml)
tilanux_wayland_protocol(fractional-scale-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/fractional-scale/fractional-scale-v1.xml)
tilanux_wayland_protocol(cursor-shape-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/cursor-shape/cursor-shape-v1.xml)
tilanux_wayland_protocol(xdg-dialog-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-dialog/xdg-dialog-v1.xml)
tilanux_wayland_protocol(xdg-activation-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-activation/xdg-activation-v1.xml)
tilanux_wayland_protocol(xdg-foreign-unstable-v2
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xdg-foreign/xdg-foreign-unstable-v2.xml)
tilanux_wayland_protocol(text-input-unstable-v3
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/text-input/text-input-unstable-v3.xml)
tilanux_wayland_protocol(xdg-toplevel-drag-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-toplevel-drag/xdg-toplevel-drag-v1.xml)
tilanux_wayland_protocol(primary-selection-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/primary-selection/primary-selection-unstable-v1.xml)
tilanux_wayland_protocol(pointer-gestures-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/pointer-gestures/pointer-gestures-unstable-v1.xml)
tilanux_wayland_protocol(xdg-output-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xdg-output/xdg-output-unstable-v1.xml)
# cursor-shape-v1 refers to the tablet tool interface.
tilanux_wayland_protocol(tablet-unstable-v2
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/tablet/tablet-unstable-v2.xml)
# Not in wayland-protocols; the same copy as tilanux-compositor's.
tilanux_wayland_protocol(virtual-keyboard-unstable-v1
    ${PROJECT_SOURCE_DIR}/protocols/virtual-keyboard-unstable-v1.xml)
tilanux_wayland_protocol(tilanux-window-hints-v1
    ${TILANUX_PROTOCOLS}/tilanux-window-hints-v1.xml)
tilanux_wayland_protocol(tilanux-surface-blur-v1
    ${TILANUX_PROTOCOLS}/tilanux-surface-blur-v1.xml)
tilanux_wayland_protocol(tilanux-shell-v1
    ${TILANUX_PROTOCOLS}/tilanux-shell-v1.xml)
tilanux_wayland_protocol(tilanux-main-menu-v1
    ${TILANUX_PROTOCOLS}/tilanux-main-menu-v1.xml)
tilanux_wayland_protocol(tilanux-status-item-v1
    ${TILANUX_PROTOCOLS}/tilanux-status-item-v1.xml)
tilanux_wayland_protocol(tilanux-window-placement-v1
    ${TILANUX_PROTOCOLS}/tilanux-window-placement-v1.xml)

add_subdirectory(CoreGraphics)

set(TILANUX_UI_PUBLIC_HEADERS
    ui/AboutDialog.h
    ui/AnimatedImage.h
    ui/Animation.h
    ui/Application.h
    ui/Canvas2d.h
    ui/BlurredCopy.h
    ui/FastBlur.h
    ui/FrameSubmission.h
    ui/BubbleShape.h
    ui/Button.h
    ui/CheckBox.h
    ui/Clipboard.h
    ui/ColorId.h
    ui/ColorMixer.h
    ui/ColorProvider.h
    ui/ComboBox.h
    ui/RowComboBox.h
    ui/DialogWindow.h
    ui/Drag.h
    ui/DropDownPopup.h
    ui/EditableText.h
    ui/FileDropArea.h
    ui/Event.h
    ui/FrameClient.h
    ui/GeometryConversions.h
    ui/GlyphRun.h
    ui/FileChooser.h
    ui/FontFile.h
    ui/HeaderBackdrop.h
    ui/HistoryGraph.h
    ui/HeaderButton.h
    ui/HeaderButtonGroup.h
    ui/Icon.h
    ui/IconImage.h
    ui/Image.h
    ui/ImageView.h
    ui/Keys.h
    ui/Label.h
    ui/Layout.h
    ui/ListView.h
    ui/Menu.h
    ui/NavigationButtons.h
    ui/Painter.h
    ui/PopupGlass.h
    ui/ProgressBar.h
    ui/CellLayout.h
    ui/RoundImageButton.h
    ui/ScrollBar.h
    ui/ScrollView.h
    ui/Scroller.h
    ui/SearchField.h
    ui/SegmentedControl.h
    ui/SidebarDivider.h
    ui/ShortcutConvention.h
    ui/Slider.h
    ui/StatusItem.h
    ui/StyledLabel.h
    ui/Subsurface.h
    ui/Switch.h
    ui/TextArea.h
    ui/TextField.h
    ui/TextLayout.h
    ui/Theme.h
    ui/Toast.h
    ui/ToggleControl.h
    ui/View.h
    ui/ViewUnderlay.h
    ui/Window.h
    ui/WindowControls.h
    ui/WindowHeader.h
    ui/WindowTabBar.h
    ui/ZoomableImageView.h
)

add_library(tilanux-ui SHARED
    CoreGraphics/gpu/EGLContext.cpp
    CoreGraphics/gpu/GLInterface.cpp
    CoreGraphics/gpu/ProgramCache.cpp
    wayland/Connection.cpp
    wayland/DataDevice.cpp
    wayland/PrimarySelection.cpp
    wayland/Selection.cpp
    wayland/Keyboard.cpp
    wayland/MainMenu.cpp
    wayland/TextInput.cpp
    wayland/ShellSurface.cpp
    wayland/WaylandWindow.cpp
    ui/AboutDialog.cpp
    ui/AnimatedImage.cpp
    ui/Animation.cpp
    ui/Appearance.cpp
    ui/Application.cpp
    ui/BubbleShape.cpp
    ui/Button.cpp
    ui/CheckBox.cpp
    ui/Clipboard.cpp
    ui/ColorMixer.cpp
    CoreGraphics/ui/ColorProfile.cpp
    ui/ColorProvider.cpp
    ui/ComboBox.cpp
    ui/RowComboBox.cpp
    ui/DialogWindow.cpp
    ui/DropDownPopup.cpp
    ui/EditableText.cpp
    ui/EmbeddedGPU.cpp
    ui/EmbeddedWindow.cpp
    ui/FontFallback.cpp
    ui/FontFile.cpp
    ui/FrameClient.cpp
    ui/GlyphRun.cpp
    ui/FileChooser.cpp
    ui/FileDropArea.cpp
    ui/FrameSubmission.cpp
    ui/HeaderBackdrop.cpp
    ui/HistoryGraph.cpp
    ui/HeaderButton.cpp
    ui/HeaderButtonGroup.cpp
    ui/Icon.cpp
    ui/IconImage.cpp
    ui/IconLoader.cpp
    ui/Image.cpp
    ui/ImageDecoder.cpp
    CoreGraphics/ui/JxlLibrary.cpp
    ui/ImageView.cpp
    ui/Label.cpp
    ui/LineBreaks.cpp
    ui/Layout.cpp
    ui/ListView.cpp
    ui/Menu.cpp
    ui/NavigationButtons.cpp
    ui/MultiEffectBlur.cpp
    ui/Painter.cpp
    CoreGraphics/ui/RasterImage.cpp
    CoreGraphics/ui/Path.cpp
    CoreGraphics/ui/Bitmap.cpp
    CoreGraphics/ui/BitmapPainter.cpp
    ui/Canvas2d.cpp
    ui/DmaBufImage.cpp
    ui/BlurredCopy.cpp
    ui/FastBlur.cpp
    ui/PlatformWindow.cpp
    ui/PopupGlass.cpp
    ui/ProgressBar.cpp
    ui/MaskedLayer.cpp
    ui/CellLayout.cpp
    CoreGraphics/ui/SmoothRectangle.cpp
    ui/RoundImageButton.cpp
    CoreGraphics/ui/RoundedPath.cpp
    ui/RoundedShape.cpp
    ui/ScrollBar.cpp
    ui/ScrollView.cpp
    ui/Scroller.cpp
    ui/SearchField.cpp
    ui/SegmentedControl.cpp
    ui/SidebarDivider.cpp
    ui/ShortcutConvention.cpp
    ui/Slider.cpp
    ui/StatusItem.cpp
    ui/StyledLabel.cpp
    ui/Subsurface.cpp
    ui/Switch.cpp
    ui/TestDriver.cpp
    ui/TestInput.cpp
    ui/TextArea.cpp
    ui/TextField.cpp
    ui/TextLayout.cpp
    ui/TextContext.cpp
    ui/TextLines.cpp
    ui/Theme.cpp
    ui/ToolkitColors.cpp
    ui/ThumbnailCache.cpp
    ui/Toast.cpp
    ui/TrustedConnection.cpp
    ui/ToggleControl.cpp
    ui/View.cpp
    ui/ViewUnderlay.cpp
    ui/Window.cpp
    ui/WindowCompositing.cpp
    ui/WindowControls.cpp
    ui/WindowRestore.cpp
    ui/WindowShell.cpp
    ui/WindowHeader.cpp
    ui/WindowTabBar.cpp
    ui/ZoomableImageView.cpp
    ${xdg-shell_SOURCES}
    ${viewporter_SOURCES}
    ${presentation-time_SOURCES}
    ${fractional-scale-v1_SOURCES}
    ${cursor-shape-v1_SOURCES}
    ${pointer-gestures-unstable-v1_SOURCES}
    ${primary-selection-unstable-v1_SOURCES}
    ${xdg-toplevel-drag-v1_SOURCES}
    ${text-input-unstable-v3_SOURCES}
    ${xdg-dialog-v1_SOURCES}
    ${xdg-activation-v1_SOURCES}
    ${xdg-foreign-unstable-v2_SOURCES}
    ${xdg-output-unstable-v1_SOURCES}
    ${tablet-unstable-v2_SOURCES}
    ${virtual-keyboard-unstable-v1_SOURCES}
    ${tilanux-window-hints-v1_SOURCES}
    ${tilanux-surface-blur-v1_SOURCES}
    ${tilanux-shell-v1_SOURCES}
    ${tilanux-main-menu-v1_SOURCES}
    ${tilanux-status-item-v1_SOURCES}
    ${tilanux-window-placement-v1_SOURCES}
)

# The glyph icons and the runtime shaders, built in so they need no install
# location.
file(GLOB TILANUX_TOOLKIT_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/data/icons/*.svg
    ${PROJECT_SOURCE_DIR}/data/shaders/*.sksl)
set(TILANUX_TOOLKIT_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/embedded_files.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" TILANUX_TOOLKIT_ICON_LIST "${TILANUX_TOOLKIT_ICONS}")
add_custom_command(OUTPUT ${TILANUX_TOOLKIT_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${TILANUX_TOOLKIT_EMBEDDED}
            -DFILES=${TILANUX_TOOLKIT_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    DEPENDS ${TILANUX_TOOLKIT_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedFiles.cmake
    VERBATIM)
target_sources(tilanux-ui PRIVATE ${TILANUX_TOOLKIT_EMBEDDED})

add_library(Tilanux::UI ALIAS tilanux-ui)

# Only the toolkit's own symbols: Skia's inline functions and the
# generated protocol code stay out of the processes that load it, the
# compositor's included.
target_link_options(tilanux-ui PRIVATE
    -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/tilanux-ui.map)
set_property(TARGET tilanux-ui APPEND PROPERTY
    LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tilanux-ui.map)

set_target_properties(tilanux-ui PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME UI
)

target_include_directories(tilanux-ui
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-ui>
    PRIVATE ${TILANUX_PROTOCOL_DIR}
)

target_link_libraries(tilanux-ui
    PUBLIC
        Tilanux::LaunchServices
        Tilanux::CoreGraphics
    PRIVATE
        skia
        PkgConfig::WaylandClient
        PkgConfig::Egl
        PkgConfig::GlesV2
        PkgConfig::Fontconfig
        PkgConfig::Xkbcommon
        PkgConfig::Systemd
        PkgConfig::ImageCodecs
        PkgConfig::Icu
        ${CMAKE_DL_LIBS}
)
target_include_directories(tilanux-ui PRIVATE ${Jxl_INCLUDE_DIRS})
target_compile_definitions(tilanux-ui PRIVATE
    TILANUX_JXL_LIBRARY="${TILANUX_jxl_SONAME}"
    TILANUX_JXL_THREADS_LIBRARY="${TILANUX_jxl_threads_SONAME}"
)

install(TARGETS tilanux-ui EXPORT TilanuxUITargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Skia stays private to one ELF object so GPU resources and caches share a context.
install(FILES CoreGraphics/ui/Path.h CoreGraphics/ui/Bitmap.h CoreGraphics/ui/BitmapPainter.h
    CoreGraphics/ui/RasterImage.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-ui/ui)
foreach(header ${TILANUX_UI_PUBLIC_HEADERS})
    get_filename_component(directory ${header} DIRECTORY)
    install(FILES ${header} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-ui/${directory})
endforeach()

# Internal host and testing contracts ship only with the platform development package.
install(FILES
    ui/Appearance.h
    ui/EmbeddedGPU.h
    ui/EmbeddedHost.h
    ui/EmbeddedWindow.h
    ui/TestDriver.h
    ui/TestInput.h
    ui/TrustedConnection.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-ui/platform)

install(EXPORT TilanuxUITargets
    NAMESPACE Tilanux::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxUI
)
