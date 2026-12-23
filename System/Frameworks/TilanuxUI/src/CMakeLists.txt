# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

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
tilanux_wayland_protocol(virtual-keyboard-unstable-v1
    ${TILANUX_PROTOCOLS}/virtual-keyboard-unstable-v1.xml)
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

add_subdirectory(${TILANUX_COREGRAPHICS_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR}/CoreGraphics)

# The header map: every installed header's source path, in this tree or
# in CoreGraphics, beside the path its consumers include.
# tilanux_ui_map_headers stages each one at its include path in the build
# tree and installs it at the same path, so the sources can be grouped by
# responsibility while ui/<Name>.h and platform/<Name>.h stay the SDK's
# include paths.
set(TILANUX_UI_PUBLIC_HEADER_MAP
    ui/ActionButton.h                    ui/ActionButton.h
    ui/FloatingCard.h                    ui/FloatingCard.h
    ui/AboutDialog.h                     ui/AboutDialog.h
    ui/AnimatedImage.h                   ui/AnimatedImage.h
    ui/Animation.h                       ui/Animation.h
    ui/Application.h                     ui/Application.h
    ui/BlurredCopy.h                     ui/BlurredCopy.h
    ui/FastBlur.h                        ui/FastBlur.h
    ui/FrameSubmission.h                 ui/FrameSubmission.h
    ui/BubbleShape.h                     ui/BubbleShape.h
    ui/Button.h                          ui/Button.h
    ui/CheckBox.h                        ui/CheckBox.h
    ui/Clipboard.h                       ui/Clipboard.h
    ui/ColorId.h                         ui/ColorId.h
    ui/ColorMixer.h                      ui/ColorMixer.h
    ui/ColorProvider.h                   ui/ColorProvider.h
    ui/ComboBox.h                        ui/ComboBox.h
    ui/RowComboBox.h                     ui/RowComboBox.h
    ui/DialogWindow.h                    ui/DialogWindow.h
    ui/Drag.h                            ui/Drag.h
    ui/DropDownPopup.h                   ui/DropDownPopup.h
    ui/EditableText.h                    ui/EditableText.h
    ui/FileDropArea.h                    ui/FileDropArea.h
    ui/Event.h                           ui/Event.h
    ui/FrameClient.h                     ui/FrameClient.h
    ui/GeometryConversions.h             ui/GeometryConversions.h
    ui/GlyphRun.h                        ui/GlyphRun.h
    ui/FileChooser.h                     ui/FileChooser.h
    ui/FontFile.h                        ui/FontFile.h
    ui/HeaderBackdrop.h                  ui/HeaderBackdrop.h
    ui/HistoryGraph.h                    ui/HistoryGraph.h
    ui/HeaderButton.h                    ui/HeaderButton.h
    ui/HeaderButtonGroup.h               ui/HeaderButtonGroup.h
    ui/Icon.h                            ui/Icon.h
    ui/IconImage.h                       ui/IconImage.h
    ui/ImageView.h                       ui/ImageView.h
    ui/Keys.h                            ui/Keys.h
    ui/Label.h                           ui/Label.h
    ui/Layout.h                          ui/Layout.h
    ui/ListView.h                        ui/ListView.h
    ui/Menu.h                            ui/Menu.h
    ui/NavigationButtons.h               ui/NavigationButtons.h
    ui/PopupGlass.h                      ui/PopupGlass.h
    ui/ProgressBar.h                     ui/ProgressBar.h
    ui/CellLayout.h                      ui/CellLayout.h
    ui/RoundImageButton.h                ui/RoundImageButton.h
    ui/ScrollBar.h                       ui/ScrollBar.h
    ui/ScrollView.h                      ui/ScrollView.h
    ui/Scroller.h                        ui/Scroller.h
    ui/SearchField.h                     ui/SearchField.h
    ui/SegmentedControl.h                ui/SegmentedControl.h
    ui/SidebarDivider.h                  ui/SidebarDivider.h
    ui/ShortcutConvention.h              ui/ShortcutConvention.h
    ui/Slider.h                          ui/Slider.h
    ui/StatusItem.h                      ui/StatusItem.h
    ui/StyledLabel.h                     ui/StyledLabel.h
    ui/Subsurface.h                      ui/Subsurface.h
    ui/Switch.h                          ui/Switch.h
    ui/TextArea.h                        ui/TextArea.h
    ui/TextField.h                       ui/TextField.h
    ui/TextLayout.h                      ui/TextLayout.h
    ui/Theme.h                           ui/Theme.h
    ui/Toast.h                           ui/Toast.h
    ui/ToggleControl.h                   ui/ToggleControl.h
    ui/View.h                            ui/View.h
    ui/ViewUnderlay.h                    ui/ViewUnderlay.h
    ui/Window.h                          ui/Window.h
    ui/WindowControls.h                  ui/WindowControls.h
    ui/WindowHeader.h                    ui/WindowHeader.h
    ui/WindowTabBar.h                    ui/WindowTabBar.h
    ui/ZoomableImageView.h               ui/ZoomableImageView.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/Canvas2d.h       ui/Canvas2d.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/Painter.h        ui/Painter.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/Image.h          ui/Image.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/Path.h           ui/Path.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/Bitmap.h         ui/Bitmap.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/BitmapPainter.h  ui/BitmapPainter.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/RasterImage.h    ui/RasterImage.h
)
# Internal host and testing contracts ship only with the platform
# development package.
set(TILANUX_UI_PLATFORM_HEADER_MAP
    ui/Appearance.h                      platform/Appearance.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/EmbeddedGPU.h    platform/EmbeddedGPU.h
    ui/EmbeddedHost.h                    platform/EmbeddedHost.h
    ui/EmbeddedWindow.h                  platform/EmbeddedWindow.h
    ui/TestDriver.h                      platform/TestDriver.h
    ui/TestInput.h                       platform/TestInput.h
    ui/TrustedConnection.h               platform/TrustedConnection.h
)

add_library(tilanux-ui SHARED
    wayland/Connection.cpp
    wayland/DataDevice.cpp
    wayland/PrimarySelection.cpp
    wayland/Selection.cpp
    wayland/Keyboard.cpp
    wayland/MainMenu.cpp
    wayland/TextInput.cpp
    wayland/ShellSurface.cpp
    wayland/WaylandWindow.cpp
    ui/ActionButton.cpp
    ui/FloatingCard.cpp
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
    ui/ColorProvider.cpp
    ui/ComboBox.cpp
    ui/RowComboBox.cpp
    ui/DialogWindow.cpp
    ui/DropDownPopup.cpp
    ui/EditableText.cpp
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
    ui/ImageView.cpp
    ui/Label.cpp
    ui/LineBreaks.cpp
    ui/Layout.cpp
    ui/ListView.cpp
    ui/Menu.cpp
    ui/NavigationButtons.cpp
    ui/BlurredCopy.cpp
    ui/FastBlur.cpp
    ui/PresentationDrawing.cpp
    ui/PlatformWindow.cpp
    ui/PopupGlass.cpp
    ui/ProgressBar.cpp
    ui/CellLayout.cpp
    ui/RoundImageButton.cpp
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
    ui/ControlColors.cpp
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
        tilanux-rendering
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
install(TARGETS tilanux-ui EXPORT TilanuxUITargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

# Skia stays private to one ELF object so GPU resources and caches share a
# context; the drawing headers install beside the toolkit's from the map.
tilanux_ui_map_headers(tilanux-ui
    STAGING_DIRECTORY ${PROJECT_BINARY_DIR}/include
    INSTALL_DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-ui
    HEADERS ${TILANUX_UI_PUBLIC_HEADER_MAP} ${TILANUX_UI_PLATFORM_HEADER_MAP}
)

install(EXPORT TilanuxUITargets
    NAMESPACE Tilanux::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxUI
)
