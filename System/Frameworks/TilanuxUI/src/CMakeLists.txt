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
    assistant/AssistantComponents.h      ui/AssistantComponents.h
    assistant/AssistantFrame.h           ui/AssistantFrame.h
    assistant/AssistantMetrics.h         ui/AssistantMetrics.h
    assistant/AssistantPage.h            ui/AssistantPage.h
    controls/ActionButton.h              ui/ActionButton.h
    controls/FloatingCard.h              ui/FloatingCard.h
    presentation/AboutDialog.h           ui/AboutDialog.h
    animation/AnimatedImage.h            ui/AnimatedImage.h
    animation/Animation.h                ui/Animation.h
    application/Application.h            ui/Application.h
    drawing/BlurredCopy.h                ui/BlurredCopy.h
    drawing/FastBlur.h                   ui/FastBlur.h
    windows/FrameSubmission.h            ui/FrameSubmission.h
    menus/BubbleShape.h                  ui/BubbleShape.h
    controls/Button.h                    ui/Button.h
    controls/CheckBox.h                  ui/CheckBox.h
    input/Clipboard.h                    ui/Clipboard.h
    appearance/ColorId.h                 ui/ColorId.h
    appearance/ColorMixer.h              ui/ColorMixer.h
    appearance/ColorProvider.h           ui/ColorProvider.h
    controls/ComboBox.h                  ui/ComboBox.h
    controls/RowComboBox.h               ui/RowComboBox.h
    presentation/DialogWindow.h          ui/DialogWindow.h
    input/Drag.h                         ui/Drag.h
    menus/DropDownPopup.h                ui/DropDownPopup.h
    text/EditableText.h                  ui/EditableText.h
    input/FileDropArea.h                 ui/FileDropArea.h
    input/Event.h                        ui/Event.h
    windows/FrameClient.h                ui/FrameClient.h
    layout/GeometryConversions.h         ui/GeometryConversions.h
    text/GlyphRun.h                      ui/GlyphRun.h
    presentation/FileChooser.h           ui/FileChooser.h
    text/FontFile.h                      ui/FontFile.h
    windows/HeaderBackdrop.h             ui/HeaderBackdrop.h
    controls/HistoryGraph.h              ui/HistoryGraph.h
    windows/HeaderButton.h               ui/HeaderButton.h
    windows/HeaderButtonGroup.h          ui/HeaderButtonGroup.h
    drawing/Icon.h                       ui/Icon.h
    drawing/IconImage.h                  ui/IconImage.h
    drawing/ImageView.h                  ui/ImageView.h
    input/Keys.h                         ui/Keys.h
    text/Label.h                         ui/Label.h
    layout/Layout.h                      ui/Layout.h
    containers/ListView.h                ui/ListView.h
    menus/Menu.h                         ui/Menu.h
    navigation/NavigationButtons.h       ui/NavigationButtons.h
    appearance/PopupGlass.h              ui/PopupGlass.h
    controls/ProgressBar.h               ui/ProgressBar.h
    layout/CellLayout.h                  ui/CellLayout.h
    controls/RoundImageButton.h          ui/RoundImageButton.h
    containers/ScrollBar.h               ui/ScrollBar.h
    containers/ScrollView.h              ui/ScrollView.h
    containers/Scroller.h                ui/Scroller.h
    controls/SearchField.h               ui/SearchField.h
    controls/SegmentedControl.h          ui/SegmentedControl.h
    navigation/SidebarDivider.h          ui/SidebarDivider.h
    input/ShortcutConvention.h           ui/ShortcutConvention.h
    controls/Slider.h                    ui/Slider.h
    menus/StatusItem.h                   ui/StatusItem.h
    text/StyledLabel.h                   ui/StyledLabel.h
    windows/Subsurface.h                 ui/Subsurface.h
    controls/Switch.h                    ui/Switch.h
    text/TextArea.h                      ui/TextArea.h
    text/TextField.h                     ui/TextField.h
    text/TextLayout.h                    ui/TextLayout.h
    appearance/Theme.h                   ui/Theme.h
    presentation/Toast.h                 ui/Toast.h
    controls/ToggleControl.h             ui/ToggleControl.h
    layout/View.h                        ui/View.h
    drawing/ViewUnderlay.h               ui/ViewUnderlay.h
    windows/Window.h                     ui/Window.h
    windows/WindowControls.h             ui/WindowControls.h
    windows/WindowHeader.h               ui/WindowHeader.h
    windows/WindowTabBar.h               ui/WindowTabBar.h
    drawing/ZoomableImageView.h          ui/ZoomableImageView.h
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
    appearance/Appearance.h              platform/Appearance.h
    ${TILANUX_COREGRAPHICS_SOURCE_DIR}/ui/EmbeddedGPU.h    platform/EmbeddedGPU.h
    platform/EmbeddedHost.h              platform/EmbeddedHost.h
    platform/EmbeddedWindow.h            platform/EmbeddedWindow.h
    platform/TestDriver.h                platform/TestDriver.h
    platform/TestInput.h                 platform/TestInput.h
    platform/TrustedConnection.h         platform/TrustedConnection.h
)

# Headers only the toolkit's own sources and in-tree tests include, at the
# paths those include; they are staged but not installed.
set(TILANUX_UI_INTERNAL_HEADER_MAP
    appearance/Appearance.h              ui/Appearance.h
    appearance/AppearanceScope.h         ui/AppearanceScope.h
    appearance/ControlColors.h           ui/ControlColors.h
    application/Translation.h            ui/Translation.h
    drawing/IconLoader.h                 ui/IconLoader.h
    drawing/ThumbnailCache.h             ui/ThumbnailCache.h
    platform/EmbeddedHost.h              ui/EmbeddedHost.h
    platform/EmbeddedPlatformWindow.h    ui/EmbeddedPlatformWindow.h
    platform/EmbeddedWindow.h            ui/EmbeddedWindow.h
    platform/PlatformWindow.h            ui/PlatformWindow.h
    platform/TestDriver.h                ui/TestDriver.h
    platform/TestInput.h                 ui/TestInput.h
    platform/TrustedConnection.h         ui/TrustedConnection.h
    text/FontFallback.h                  ui/FontFallback.h
    text/LineBreakUnicode.h              ui/LineBreakUnicode.h
    text/LineBreaks.h                    ui/LineBreaks.h
    text/TextConfiguration.h             ui/TextConfiguration.h
    text/TextContext.h                   ui/TextContext.h
    text/TextLines.h                     ui/TextLines.h
    windows/FrameSubmissionPrivate.h     ui/FrameSubmissionPrivate.h
    windows/Layer.h                      ui/Layer.h
    windows/WindowBackdropPrivate.h      ui/WindowBackdropPrivate.h
    platform/wayland/Connection.h        wayland/Connection.h
    platform/wayland/DataDevice.h        wayland/DataDevice.h
    platform/wayland/Keyboard.h          wayland/Keyboard.h
    platform/wayland/MainMenu.h          wayland/MainMenu.h
    platform/wayland/PrimarySelection.h  wayland/PrimarySelection.h
    platform/wayland/Selection.h         wayland/Selection.h
    platform/wayland/ShellSurface.h      wayland/ShellSurface.h
    platform/wayland/TextInput.h         wayland/TextInput.h
    platform/wayland/WaylandWindow.h     wayland/WaylandWindow.h
)

add_library(tilanux-ui SHARED
    platform/wayland/Connection.cpp
    platform/wayland/DataDevice.cpp
    platform/wayland/PrimarySelection.cpp
    platform/wayland/Selection.cpp
    platform/wayland/Keyboard.cpp
    platform/wayland/MainMenu.cpp
    platform/wayland/TextInput.cpp
    platform/wayland/ShellSurface.cpp
    platform/wayland/WaylandWindow.cpp
    assistant/AssistantComponents.cpp
    assistant/AssistantFrame.cpp
    assistant/AssistantMetrics.cpp
    assistant/AssistantPage.cpp
    controls/ActionButton.cpp
    controls/FloatingCard.cpp
    presentation/AboutDialog.cpp
    animation/AnimatedImage.cpp
    animation/Animation.cpp
    appearance/Appearance.cpp
    application/Application.cpp
    menus/BubbleShape.cpp
    controls/Button.cpp
    controls/CheckBox.cpp
    input/Clipboard.cpp
    appearance/ColorMixer.cpp
    appearance/ColorProvider.cpp
    controls/ComboBox.cpp
    controls/RowComboBox.cpp
    presentation/DialogWindow.cpp
    menus/DropDownPopup.cpp
    text/EditableText.cpp
    platform/EmbeddedWindow.cpp
    text/FontFallback.cpp
    text/FontFile.cpp
    windows/FrameClient.cpp
    text/GlyphRun.cpp
    presentation/FileChooser.cpp
    input/FileDropArea.cpp
    windows/FrameSubmission.cpp
    windows/HeaderBackdrop.cpp
    controls/HistoryGraph.cpp
    windows/HeaderButton.cpp
    windows/HeaderButtonGroup.cpp
    drawing/Icon.cpp
    drawing/IconImage.cpp
    drawing/IconLoader.cpp
    drawing/ImageView.cpp
    text/Label.cpp
    text/LineBreaks.cpp
    layout/Layout.cpp
    containers/ListView.cpp
    menus/Menu.cpp
    navigation/NavigationButtons.cpp
    drawing/BlurredCopy.cpp
    drawing/FastBlur.cpp
    drawing/PresentationDrawing.cpp
    platform/PlatformWindow.cpp
    appearance/PopupGlass.cpp
    controls/ProgressBar.cpp
    layout/CellLayout.cpp
    controls/RoundImageButton.cpp
    containers/ScrollBar.cpp
    containers/ScrollView.cpp
    containers/Scroller.cpp
    controls/SearchField.cpp
    controls/SegmentedControl.cpp
    navigation/SidebarDivider.cpp
    input/ShortcutConvention.cpp
    controls/Slider.cpp
    menus/StatusItem.cpp
    text/StyledLabel.cpp
    windows/Subsurface.cpp
    controls/Switch.cpp
    platform/TestDriver.cpp
    platform/TestInput.cpp
    text/TextArea.cpp
    text/TextField.cpp
    text/TextLayout.cpp
    text/TextContext.cpp
    text/TextLines.cpp
    appearance/Theme.cpp
    appearance/ControlColors.cpp
    drawing/ThumbnailCache.cpp
    presentation/Toast.cpp
    platform/TrustedConnection.cpp
    controls/ToggleControl.cpp
    layout/View.cpp
    drawing/ViewUnderlay.cpp
    windows/Window.cpp
    windows/WindowCompositing.cpp
    windows/WindowControls.cpp
    windows/WindowRestore.cpp
    windows/WindowShell.cpp
    windows/WindowHeader.cpp
    windows/WindowTabBar.cpp
    drawing/ZoomableImageView.cpp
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

# The build tree resolves ui/ and wayland/ through the staged header map
# below, not through the grouped source directories.
target_include_directories(tilanux-ui
    PUBLIC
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
    INTERNAL_HEADERS ${TILANUX_UI_INTERNAL_HEADER_MAP}
)

install(EXPORT TilanuxUITargets
    NAMESPACE Tilanux::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxUI
)
