# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)

project(tilanux-compositor
    VERSION 1.0
    DESCRIPTION "Tilanux Wayland compositor and window manager"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The embedded shells live in System/Shells and build in this project.
# Their headers are included as Shells/<path>, relative to System.
cmake_path(SET TILANUX_SHELLS_DIR NORMALIZE "${PROJECT_SOURCE_DIR}/../../Shells")
cmake_path(GET TILANUX_SHELLS_DIR PARENT_PATH TILANUX_SYSTEM_DIR)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

include(GNUInstallDirs)
option(BUILD_TESTING "Build the test suite" OFF)
include(CTest)
# Each test runs apart from the running desktop (tests/isolate.py): its own
# session bus, runtime directory and home, with the account's home out of
# reach.
if(BUILD_TESTING)
    find_program(TILANUX_PYTHON python3 REQUIRED)
    find_program(TILANUX_DBUS_RUN_SESSION dbus-run-session REQUIRED)
    set(TILANUX_TEST_RECORD ${CMAKE_BINARY_DIR}/Testing/isolation)
    set(CMAKE_TEST_LAUNCHER ${TILANUX_PYTHON} ${PROJECT_SOURCE_DIR}/tests/isolate.py
        --keep ${PROJECT_SOURCE_DIR} --keep ${CMAKE_BINARY_DIR}
        --record ${TILANUX_TEST_RECORD}/writes.log -- ${TILANUX_DBUS_RUN_SESSION} --)
endif()

find_package(PkgConfig REQUIRED)
find_package(TilanuxUI REQUIRED)
pkg_check_modules(TitleText REQUIRED IMPORTED_TARGET harfbuzz freetype2 fontconfig icu-uc icu-i18n)
pkg_check_modules(WaylandServer REQUIRED IMPORTED_TARGET wayland-server>=1.23)
pkg_check_modules(Libseat REQUIRED IMPORTED_TARGET libseat)
pkg_check_modules(Libdrm REQUIRED IMPORTED_TARGET libdrm)
pkg_check_modules(Gbm REQUIRED IMPORTED_TARGET gbm)
pkg_check_modules(Egl REQUIRED IMPORTED_TARGET egl)
pkg_check_modules(GlesV2 REQUIRED IMPORTED_TARGET glesv2)
pkg_check_modules(Xkbcommon REQUIRED IMPORTED_TARGET xkbcommon)
pkg_check_modules(Libinput REQUIRED IMPORTED_TARGET libinput)
pkg_check_modules(Libudev REQUIRED IMPORTED_TARGET libudev)
pkg_check_modules(WaylandProtocols REQUIRED wayland-protocols>=1.39)
find_path(TILANUX_PROTOCOLS tilanux-shell-v1.xml PATH_SUFFIXES share/tilanux/protocols REQUIRED)
pkg_get_variable(WAYLAND_PROTOCOLS_DATADIR wayland-protocols pkgdatadir)
pkg_get_variable(WAYLAND_SCANNER wayland-scanner wayland_scanner)

set(TILANUX_PROTOCOL_DIR ${CMAKE_BINARY_DIR}/wayland-protocols)
file(MAKE_DIRECTORY ${TILANUX_PROTOCOL_DIR})

function(tilanux_wayland_protocol name xml)
    set(code ${TILANUX_PROTOCOL_DIR}/${name}-protocol.c)
    set(server ${TILANUX_PROTOCOL_DIR}/${name}-server-protocol.h)
    set(client ${TILANUX_PROTOCOL_DIR}/${name}-client-protocol.h)
    add_custom_command(OUTPUT ${code}
        COMMAND ${WAYLAND_SCANNER} private-code ${xml} ${code}
        DEPENDS ${xml} VERBATIM)
    add_custom_command(OUTPUT ${server}
        COMMAND ${WAYLAND_SCANNER} server-header ${xml} ${server}
        DEPENDS ${xml} VERBATIM)
    add_custom_command(OUTPUT ${client}
        COMMAND ${WAYLAND_SCANNER} client-header ${xml} ${client}
        DEPENDS ${xml} VERBATIM)
    set(${name}_SOURCES ${code} ${server} ${client} PARENT_SCOPE)
endfunction()

tilanux_wayland_protocol(ext-idle-notify-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/ext-idle-notify/ext-idle-notify-v1.xml)
tilanux_wayland_protocol(idle-inhibit-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/idle-inhibit/idle-inhibit-unstable-v1.xml)
tilanux_wayland_protocol(pointer-constraints-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml)
tilanux_wayland_protocol(pointer-gestures-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/pointer-gestures/pointer-gestures-unstable-v1.xml)
tilanux_wayland_protocol(relative-pointer-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/relative-pointer/relative-pointer-unstable-v1.xml)
tilanux_wayland_protocol(keyboard-shortcuts-inhibit-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/keyboard-shortcuts-inhibit/keyboard-shortcuts-inhibit-unstable-v1.xml)

tilanux_wayland_protocol(presentation-time
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/presentation-time/presentation-time.xml)
tilanux_wayland_protocol(fractional-scale-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/fractional-scale/fractional-scale-v1.xml)
tilanux_wayland_protocol(xdg-output-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xdg-output/xdg-output-unstable-v1.xml)
tilanux_wayland_protocol(viewporter
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/viewporter/viewporter.xml)
tilanux_wayland_protocol(xdg-activation-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-activation/xdg-activation-v1.xml)
tilanux_wayland_protocol(xdg-shell
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/xdg-shell/xdg-shell.xml)
tilanux_wayland_protocol(xdg-decoration
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml)
tilanux_wayland_protocol(xdg-dialog-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-dialog/xdg-dialog-v1.xml)
tilanux_wayland_protocol(xdg-foreign-unstable-v2
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xdg-foreign/xdg-foreign-unstable-v2.xml)
tilanux_wayland_protocol(xdg-toplevel-drag-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/xdg-toplevel-drag/xdg-toplevel-drag-v1.xml)

tilanux_wayland_protocol(linux-dmabuf-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/stable/linux-dmabuf/linux-dmabuf-v1.xml)

tilanux_wayland_protocol(linux-drm-syncobj-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/linux-drm-syncobj/linux-drm-syncobj-v1.xml)

set(TILANUX_PRIVATE_PROTOCOL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/protocols)
tilanux_wayland_protocol(tilanux-shell-v1
    ${TILANUX_PROTOCOLS}/tilanux-shell-v1.xml)
tilanux_wayland_protocol(tilanux-computer-control-v1
    ${TILANUX_PROTOCOLS}/tilanux-computer-control-v1.xml)

tilanux_wayland_protocol(cursor-shape-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/cursor-shape/cursor-shape-v1.xml)
# cursor-shape's tablet-tool argument references this interface at link time.
# Generate its descriptors only; no tablet global or capability is advertised.
tilanux_wayland_protocol(tablet-v2
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/tablet/tablet-unstable-v2.xml)
tilanux_wayland_protocol(tilanux-window-hints-v1
    ${TILANUX_PROTOCOLS}/tilanux-window-hints-v1.xml)
tilanux_wayland_protocol(tilanux-surface-blur-v1
    ${TILANUX_PROTOCOLS}/tilanux-surface-blur-v1.xml)
tilanux_wayland_protocol(tilanux-status-item-v1
    ${TILANUX_PROTOCOLS}/tilanux-status-item-v1.xml)
tilanux_wayland_protocol(tilanux-main-menu-v1
    ${TILANUX_PROTOCOLS}/tilanux-main-menu-v1.xml)
tilanux_wayland_protocol(tilanux-window-placement-v1
    ${TILANUX_PROTOCOLS}/tilanux-window-placement-v1.xml)
tilanux_wayland_protocol(ext-data-control-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/ext-data-control/ext-data-control-v1.xml)
tilanux_wayland_protocol(wlr-data-control-unstable-v1
    ${CMAKE_CURRENT_SOURCE_DIR}/protocols/wlr-data-control-unstable-v1.xml)
tilanux_wayland_protocol(primary-selection-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/primary-selection/primary-selection-unstable-v1.xml)
tilanux_wayland_protocol(appmenu ${CMAKE_CURRENT_SOURCE_DIR}/protocols/appmenu.xml)
tilanux_wayland_protocol(gtk-shell ${CMAKE_CURRENT_SOURCE_DIR}/protocols/gtk-shell.xml)
tilanux_wayland_protocol(ext-image-capture-source-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/ext-image-capture-source/ext-image-capture-source-v1.xml)
tilanux_wayland_protocol(ext-image-copy-capture-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/ext-image-copy-capture/ext-image-copy-capture-v1.xml)
tilanux_wayland_protocol(ext-foreign-toplevel-list-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/staging/ext-foreign-toplevel-list/ext-foreign-toplevel-list-v1.xml)
tilanux_wayland_protocol(text-input-unstable-v1
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/text-input/text-input-unstable-v1.xml)
tilanux_wayland_protocol(text-input-unstable-v3
    ${WAYLAND_PROTOCOLS_DATADIR}/unstable/text-input/text-input-unstable-v3.xml)
tilanux_wayland_protocol(input-method-unstable-v2
    ${TILANUX_PRIVATE_PROTOCOL_DIR}/input-method-unstable-v2.xml)
tilanux_wayland_protocol(virtual-keyboard-unstable-v1
    ${TILANUX_PROTOCOLS}/virtual-keyboard-unstable-v1.xml)
add_library(tilanux-protocols STATIC
    ${text-input-unstable-v1_SOURCES}
    ${text-input-unstable-v3_SOURCES}
    ${input-method-unstable-v2_SOURCES}
    ${virtual-keyboard-unstable-v1_SOURCES}
    ${ext-idle-notify-v1_SOURCES}
    ${idle-inhibit-unstable-v1_SOURCES}
    ${pointer-constraints-unstable-v1_SOURCES}
    ${pointer-gestures-unstable-v1_SOURCES}
    ${relative-pointer-unstable-v1_SOURCES}
    ${keyboard-shortcuts-inhibit-unstable-v1_SOURCES}
    ${ext-image-capture-source-v1_SOURCES} ${ext-image-copy-capture-v1_SOURCES}
    ${ext-foreign-toplevel-list-v1_SOURCES}
    ${xdg-activation-v1_SOURCES}
    ${appmenu_SOURCES}
    ${gtk-shell_SOURCES}
    ${primary-selection-unstable-v1_SOURCES}
    ${presentation-time_SOURCES}
    ${viewporter_SOURCES}
    ${fractional-scale-v1_SOURCES}
    ${xdg-output-unstable-v1_SOURCES}
    ${ext-data-control-v1_SOURCES} ${wlr-data-control-unstable-v1_SOURCES}
    ${tilanux-window-hints-v1_SOURCES} ${tilanux-surface-blur-v1_SOURCES} ${xdg-shell_SOURCES} ${xdg-decoration_SOURCES}
    ${tilanux-status-item-v1_SOURCES}
    ${tilanux-main-menu-v1_SOURCES}
    ${tilanux-window-placement-v1_SOURCES}
    ${xdg-dialog-v1_SOURCES}
    ${xdg-foreign-unstable-v2_SOURCES}
    ${xdg-toplevel-drag-v1_SOURCES}
    ${cursor-shape-v1_SOURCES} ${tablet-v2_SOURCES} ${linux-dmabuf-v1_SOURCES}
    ${linux-drm-syncobj-v1_SOURCES} ${tilanux-shell-v1_SOURCES}
    ${tilanux-computer-control-v1_SOURCES})
target_include_directories(tilanux-protocols PUBLIC ${TILANUX_PROTOCOL_DIR})
target_link_libraries(tilanux-protocols PUBLIC PkgConfig::WaylandServer)
set_target_properties(tilanux-protocols PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-core STATIC
    src/core/Logging.cpp
    src/core/Logging.h
    src/core/MainLoop.cpp
    src/core/MainLoop.h
    src/core/Preferences.cpp
    src/core/Preferences.h
    src/core/ProcessEnvironment.cpp
    src/core/ProcessEnvironment.h
)
target_include_directories(tilanux-core PUBLIC src ${TILANUX_SYSTEM_DIR})
target_link_libraries(tilanux-core PUBLIC Tilanux::Foundation)
set_target_properties(tilanux-core PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-display STATIC
    src/display/CallbackNativeDisplayDelegate.cpp
    src/display/CallbackNativeDisplayDelegate.h
    src/display/DisplayConfigurationController.cpp
    src/display/DisplayConfigurationController.h
    src/display/DisplayConfigurator.cpp
    src/display/DisplayConfigurator.h
    src/display/DisplayConfigurationValidator.cpp
    src/display/DisplayConfigurationValidator.h
    src/display/DisplayIdentity.cpp
    src/display/DisplayIdentity.h
    src/display/DisplayTopologyCoordinator.cpp
    src/display/DisplayTopologyCoordinator.h
    src/display/DisplayManager.cpp
    src/display/DisplayManager.h
    src/display/DisplayPreferences.cpp
    src/display/DisplayPreferences.h
    src/display/DisplayLayout.cpp
    src/display/DisplayLayout.h
    src/display/DisplayTransform.cpp
    src/display/DisplayTransform.h
    src/display/MirrorTransform.cpp
    src/display/MirrorTransform.h
    src/display/DisplayTypes.cpp
    src/display/DisplayTypes.h
    src/display/Edid.cpp
    src/display/Edid.h
    src/display/NativeDisplayDelegate.h
    src/display/NightLight.cpp
    src/display/NightLight.h
    src/display/RecommendedScale.cpp
    src/display/RecommendedScale.h
)
target_include_directories(tilanux-display PUBLIC src)
target_link_libraries(tilanux-display PUBLIC tilanux-core Tilanux::Foundation)
set_target_properties(tilanux-display PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-display-ipc STATIC
    src/ipc/DisplayConfigService.cpp
    src/ipc/DisplayConfigService.h
    src/ipc/DisplayDBusTypes.cpp
    src/ipc/DisplayDBusTypes.h
)
target_include_directories(tilanux-display-ipc PUBLIC src)
target_link_libraries(tilanux-display-ipc PUBLIC tilanux-display)
set_target_properties(tilanux-display-ipc PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland STATIC
    src/wayland/ClientTracker.cpp
    src/wayland/ClientTracker.h
    src/wayland/ScopedWl.h
    src/wayland/ResourceReference.h
    src/wayland/SerialTracker.cpp
    src/wayland/SerialTracker.h
    src/wayland/Server.cpp
    src/wayland/Server.h
    src/wayland/ServerUtil.cpp
    src/wayland/ServerUtil.h
    src/wayland/SecurityDelegate.cpp
    src/wayland/SecurityDelegate.h
)

target_include_directories(tilanux-wayland PUBLIC src)
target_link_libraries(tilanux-wayland PUBLIC tilanux-core PkgConfig::WaylandServer)
set_target_properties(tilanux-wayland PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-sync STATIC
    src/render/SyncFence.cpp
    src/render/SyncFence.h
    src/render/DRMSyncobj.cpp
    src/render/DRMSyncobj.h
)
target_include_directories(tilanux-sync PUBLIC src)
target_link_libraries(tilanux-sync PUBLIC tilanux-core PkgConfig::Libdrm)
set_target_properties(tilanux-sync PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-scene STATIC
    src/scene/WindowVisualNode.cpp
    src/scene/Motion.cpp
    src/scene/Motion.h
    src/scene/SnapPreviewNode.cpp
    src/scene/SnapPreviewNode.h
    src/scene/ScreenTransitionNode.cpp
    src/scene/ScreenTransitionNode.h
    src/scene/DeskSwitchNode.cpp
    src/scene/DeskSwitchNode.h
    src/scene/FingerTrack.cpp
    src/scene/FingerTrack.h
    src/scene/OverviewNode.cpp
    src/scene/OverviewNode.h
    src/scene/SlideOutNode.cpp
    src/scene/SlideOutNode.h
    src/scene/WindowAnimation.cpp
    src/scene/WindowAnimationRender.cpp
    src/scene/WindowAnimation.h
    src/scene/Node.cpp
    src/scene/Node.h
    src/scene/Scene.cpp
    src/scene/Scene.h
    src/scene/SurfaceNode.cpp
    src/scene/SurfaceNode.h
    src/scene/WallpaperNode.cpp
    src/scene/WallpaperNode.h
    src/scene/OverlayCandidate.cpp
    src/scene/OverlayCandidate.h
    src/render/CursorSink.h
    src/render/Scanout.h
    src/render/Renderer.cpp
    src/render/Renderer.h
    src/render/RoundedShape.cpp
    src/render/RoundedShape.h
    src/render/ShapeMask.cpp
    src/render/ShapeMask.h
    src/render/OutputRenderContext.h
    src/render/DmaBuf.h
    src/render/Texture.h
    src/render/VideoFrame.cpp
    src/render/VideoFrame.h
)
target_include_directories(tilanux-scene PUBLIC src)
target_link_libraries(tilanux-scene PUBLIC tilanux-core tilanux-sync Tilanux::Foundation Tilanux::UI)
set_target_properties(tilanux-scene PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-compositor-core STATIC
    src/compositor/Buffer.cpp
    src/compositor/Buffer.h
    src/compositor/DmaBufBuffer.cpp
    src/compositor/DmaBufBuffer.h
    src/compositor/Compositor.cpp
    src/compositor/Compositor.h
    src/compositor/ShmPool.cpp
    src/compositor/ShmPool.h
    src/compositor/SubSurface.cpp
    src/compositor/SubSurface.h
    src/wayland/protocols/WpPresentation.cpp
    src/compositor/Output.h
    src/compositor/OutputScale.h
    src/wayland/protocols/WpFractionalScale.cpp
    src/wayland/protocols/WpFractionalScale.h
    src/wayland/protocols/WlSubcompositor.cpp
    src/wayland/protocols/WlSubcompositor.h
    src/wayland/protocols/ImageCapture.cpp
    src/compositor/CaptureSource.h
    src/wayland/protocols/WlOutput.cpp
    src/wayland/protocols/WlOutput.h
    src/wayland/protocols/WpViewporter.cpp
    src/wayland/protocols/WpViewporter.h
    src/compositor/Surface.cpp
    src/compositor/Surface.h
    src/compositor/MenuModel.h
    src/wayland/protocols/WlCompositor.cpp
    src/wayland/protocols/WlCompositor.h
    src/wayland/protocols/WlShm.cpp
    src/wayland/protocols/WlShm.h
)
target_include_directories(tilanux-compositor-core PUBLIC src)
target_link_libraries(tilanux-compositor-core PUBLIC tilanux-wayland tilanux-scene tilanux-protocols
    Tilanux::UI)
set_target_properties(tilanux-compositor-core PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-input-dbus STATIC src/input/DBusExport.cpp src/input/DBusExport.h)
target_include_directories(tilanux-input-dbus PUBLIC src)
target_link_libraries(tilanux-input-dbus PUBLIC tilanux-core Tilanux::Foundation)

add_library(tilanux-mouse-settings STATIC
    src/input/MouseSettings.cpp
    src/input/MouseSettings.h
    src/input/PointerAcceleration.cpp
    src/input/PointerAcceleration.h
    src/input/TouchpadClick.cpp
    src/input/TouchpadClick.h
    src/input/TouchpadSettings.cpp
    src/input/TouchpadSettings.h
    src/input/TouchscreenSettings.cpp
    src/input/TouchscreenSettings.h
)
target_include_directories(tilanux-mouse-settings PUBLIC src)
target_link_libraries(tilanux-mouse-settings PUBLIC tilanux-input-dbus)

add_library(tilanux-keyboard-settings STATIC
    src/input/KeyboardSettings.cpp
    src/input/KeyboardSettings.h
)
target_include_directories(tilanux-keyboard-settings PUBLIC src)
target_link_libraries(tilanux-keyboard-settings PUBLIC tilanux-input-dbus)

add_library(tilanux-input-method-settings STATIC
    src/input/InputMethodSettings.cpp
    src/input/InputMethodSettings.h
)
target_include_directories(tilanux-input-method-settings PUBLIC src)
target_link_libraries(tilanux-input-method-settings PUBLIC tilanux-input-dbus)

add_library(tilanux-input STATIC
    src/clipboard/Selection.cpp
    src/clipboard/Selection.h
    src/clipboard/StoredSource.cpp
    src/clipboard/StoredSource.h
    src/input/Types.cpp
    src/input/Types.h
    src/input/XkbTracker.cpp
    src/input/XkbTracker.h
    src/input/KeyTranslator.cpp
    src/input/KeyTranslator.h
    src/input/HitTest.cpp
    src/input/HitTest.h
    src/input/KeyboardDelegate.h
    src/input/PointerDelegate.h
    src/input/SeatObserver.h
    src/input/Drag.cpp
    src/input/Drag.h
    src/input/Seat.cpp
    src/input/Seat.h
    src/input/Keyboard.cpp
    src/input/Keyboard.h
    src/input/Pointer.cpp
    src/input/Pointer.h
    src/input/Touch.cpp
    src/input/Touch.h
    src/input/TouchDelegate.h
    src/input/PointerConstraintDelegate.h
    src/input/PointerConstraints.cpp
    src/input/PointerConstraints.h
    src/input/GestureFilter.h
    src/input/PointerGestureDelegate.h
    src/input/RelativePointerDelegate.h
    src/input/ShortcutsInhibition.cpp
    src/input/ShortcutsInhibition.h
    src/input/EventSink.h
    src/input/InputManager.cpp
    src/input/InputManager.h
)
target_include_directories(tilanux-input PUBLIC src)
target_link_libraries(tilanux-input PUBLIC tilanux-display tilanux-compositor-core Tilanux::Foundation
    PkgConfig::Xkbcommon)
set_target_properties(tilanux-input PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wm STATIC
    src/wm/Types.cpp
    src/wm/Types.h
    src/wm/WmEvent.cpp
    src/wm/WmEvent.h
    src/wm/AnchoredPlacement.cpp
    src/wm/AnchoredPlacement.h
    src/wm/Placement.cpp
    src/wm/Placement.h
    src/wm/Stacking.cpp
    src/wm/Stacking.h
    src/wm/WorkArea.cpp
    src/wm/WorkArea.h
    src/wm/WindowObserver.h
    src/wm/WindowVisualController.cpp
    src/wm/WindowVisualController.h
    src/decoration/WindowVisualStyle.cpp
    src/decoration/WindowVisualStyle.h
    src/wm/Window.cpp
    src/wm/Window.h
    src/wm/WindowShadow.h
    src/wm/ShadowTypes.cpp
    src/wm/ShadowTypes.h
    src/wm/ShadowControllerDelegate.h
    src/wm/ShadowController.cpp
    src/wm/ShadowController.h
    src/wm/WmShadowControllerDelegate.cpp
    src/wm/WmShadowControllerDelegate.h
    src/wm/WindowState.cpp
    src/wm/WindowState.h
    src/wm/Activation.cpp
    src/wm/Activation.h
    src/wm/TransientManager.cpp
    src/wm/TransientManager.h
    src/wm/WindowModalityController.cpp
    src/wm/WindowModalityController.h
    src/wm/WindowPositioner.cpp
    src/wm/WindowPositioner.h
    src/wm/WindowSnap.cpp
    src/wm/WindowSnap.h
    src/wm/ResizeHandles.cpp
    src/wm/ResizeHandles.h
    src/wm/WindowResizer.cpp
    src/wm/WindowResizer.h
    src/wm/SnapDragController.cpp
    src/wm/SnapDragController.h
    src/wm/ToplevelEventHandler.cpp
    src/wm/ToplevelEventHandler.h
    src/wm/ToplevelDrag.cpp
    src/wm/ToplevelDrag.h
    src/wm/WindowManager.cpp
    src/wm/WindowManager.h
    src/wm/QuitAll.cpp
    src/wm/QuitAll.h
    src/wm/DockLayoutManager.cpp
    src/wm/DockLayoutManager.h
    src/wm/DockPreferences.cpp
    src/wm/DockPreferences.h
    src/wm/ShellSurface.cpp
    src/wm/ShellSurfaceGeometry.cpp
    src/wm/ShellSurfacePopup.cpp
    src/wm/ShellSurface.h
    src/wm/ShowDesktopController.cpp
    src/wm/ShowDesktopController.h
    src/wm/StatusItems.cpp
    src/wm/StatusItems.h
    src/wm/MruWindowTracker.cpp
    src/wm/MruWindowTracker.h
    src/wm/WindowCycleController.cpp
    src/wm/WindowCycleController.h
    src/wm/desks/Desk.cpp
    src/wm/desks/Desk.h
    src/wm/desks/DeskAnimation.cpp
    src/wm/desks/DeskAnimation.h
    src/wm/desks/DesksController.cpp
    src/wm/desks/DesksController.h
    src/wm/desks/DeskPreferences.cpp
    src/wm/desks/DeskPreferences.h
    src/wm/gestures/WmGestureHandler.cpp
    src/wm/gestures/WmGestureHandler.h
    src/wm/overview/OverviewController.cpp
    src/wm/overview/OverviewController.h
    src/wm/overview/OverviewLayout.cpp
    src/wm/overview/OverviewLayout.h
    src/wm/DemoController.cpp
    src/wm/DemoController.h
)
target_include_directories(tilanux-wm PUBLIC src)
target_link_libraries(tilanux-wm PUBLIC tilanux-input tilanux-compositor-core tilanux-display
    tilanux-core Tilanux::Foundation)
set_target_properties(tilanux-wm PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-decoration STATIC
    src/decoration/Shadow.cpp
    src/decoration/Shadow.h
    src/decoration/ShadowNode.cpp
    src/decoration/ShadowNode.h
    src/decoration/Raster.cpp
    src/decoration/Raster.h
    src/decoration/Text.cpp
    src/decoration/Text.h
    src/decoration/DecorationTheme.cpp
    src/decoration/DecorationTheme.h
    src/decoration/OverviewWindowFrame.cpp
    src/decoration/OverviewWindowFrame.h
    src/decoration/CaptionButton.cpp
    src/decoration/CaptionButton.h
    src/decoration/DecorationNode.cpp
    src/decoration/DecorationNode.h
    src/decoration/Decoration.cpp
    src/decoration/Decoration.h
    src/decoration/ThemePreferences.cpp
    src/decoration/ThemePreferences.h
)
target_include_directories(tilanux-decoration PUBLIC src)
target_link_libraries(tilanux-decoration PUBLIC tilanux-wm tilanux-scene Tilanux::UI
    PRIVATE PkgConfig::TitleText)
set_target_properties(tilanux-decoration PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland-input STATIC
    src/wayland/protocols/InputMethod.cpp
    src/wayland/protocols/InputMethod.h
    src/wayland/protocols/TextInput.h
    src/wayland/protocols/TextInputV3.cpp
    src/wayland/protocols/ZwpTextInputV1.cpp
    src/wayland/InputMethodLauncher.cpp
    src/wayland/InputMethodLauncher.h
    src/wayland/protocols/IdleNotify.cpp
    src/wayland/protocols/ZwpIdleInhibitManager.cpp
    src/wayland/protocols/ZwpKeyboardShortcutsInhibitManager.cpp
    src/wayland/protocols/ZwpKeyboardShortcutsInhibitManager.h
    src/wayland/protocols/ZwpPointerConstraints.cpp
    src/wayland/protocols/ZwpPointerGestures.cpp
    src/wayland/protocols/ZwpPointerGestures.h
    src/wayland/protocols/ZwpPointerConstraints.h
    src/wayland/protocols/ZwpRelativePointerManager.cpp
    src/wayland/protocols/ZwpRelativePointerManager.h
    src/wayland/IdleInhibition.cpp
    src/wayland/IdleInhibition.h
    src/wayland/protocols/CursorShape.cpp
    src/wayland/protocols/WlSeat.cpp
    src/wayland/protocols/WlSeat.h
    src/wayland/protocols/WaylandKeyboardDelegate.cpp
    src/wayland/protocols/WaylandKeyboardDelegate.h
    src/wayland/protocols/WaylandPointerDelegate.cpp
    src/wayland/protocols/WaylandPointerDelegate.h
    src/wayland/protocols/WaylandTouchDelegate.cpp
    src/wayland/protocols/WaylandTouchDelegate.h
    src/wayland/protocols/DataControl.cpp
    src/wayland/protocols/DataControl.h
    src/wayland/protocols/PrimarySelection.cpp
    src/wayland/protocols/PrimarySelection.h
    src/wayland/protocols/WlDataDeviceManager.cpp
    src/wayland/protocols/WlDataDeviceManager.h
)
target_include_directories(tilanux-wayland-input PUBLIC src)
target_link_libraries(tilanux-wayland-input PUBLIC tilanux-input tilanux-wayland)
set_target_properties(tilanux-wayland-input PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-session STATIC
    src/session/ApplicationsService.cpp
    src/session/ApplicationsService.h
    src/session/PowerButton.cpp
    src/session/PowerButton.h
    src/session/ScreenSaverService.cpp
    src/session/ScreenSaverService.h
    src/session/SecureContainer.cpp
    src/session/SecureContainer.h
    src/session/SessionController.cpp
    src/session/SessionController.h
    src/session/SessionState.h
    src/session/SessionTeardown.cpp
    src/session/SessionTeardown.h
    src/session/SleepLock.cpp
    src/session/SleepLock.h
    src/session/WindowDebugService.cpp
    src/session/WindowDebugService.h
)
target_include_directories(tilanux-session PUBLIC src)
target_link_libraries(tilanux-session PUBLIC tilanux-compositor-core tilanux-wm Tilanux::UI)
set_target_properties(tilanux-session PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-computer-control STATIC
    src/computer_control/Controller.cpp
    src/computer_control/Controller.h
    src/computer_control/PermissionConsent.cpp
    src/computer_control/PermissionConsent.h
    src/computer_control/RememberedApps.cpp
    src/computer_control/RememberedApps.h
)
target_include_directories(tilanux-computer-control PUBLIC src)
target_link_libraries(tilanux-computer-control PUBLIC tilanux-input tilanux-input-dbus Tilanux::Foundation)
set_target_properties(tilanux-computer-control PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-accelerators STATIC
    src/accelerators/Accelerator.cpp
    src/accelerators/Accelerator.h
    src/accelerators/AcceleratorActions.cpp
    src/accelerators/AcceleratorActions.h
    src/accelerators/AcceleratorCommands.cpp
    src/accelerators/AcceleratorCommands.h
    src/accelerators/AcceleratorConfiguration.cpp
    src/accelerators/AcceleratorConfiguration.h
    src/accelerators/AcceleratorController.cpp
    src/accelerators/AcceleratorController.h
    src/accelerators/AcceleratorDelegate.cpp
    src/accelerators/AcceleratorDelegate.h
    src/accelerators/AcceleratorFilter.cpp
    src/accelerators/AcceleratorFilter.h
    src/accelerators/AcceleratorHistory.cpp
    src/accelerators/AcceleratorHistory.h
    src/accelerators/AcceleratorLaunchpadStateMachine.cpp
    src/accelerators/AcceleratorLaunchpadStateMachine.h
    src/accelerators/AcceleratorManager.cpp
    src/accelerators/AcceleratorManager.h
    src/accelerators/AcceleratorMap.h
    src/accelerators/AcceleratorService.cpp
    src/accelerators/AcceleratorService.h
    src/accelerators/AcceleratorTable.h
    src/accelerators/HotCornerController.cpp
    src/accelerators/HotCornerController.h
    src/accelerators/HotCornerSettings.cpp
    src/accelerators/HotCornerSettings.h
    src/accelerators/MenuShortcut.cpp
    src/accelerators/MenuShortcut.h
)
target_include_directories(tilanux-accelerators PUBLIC src)
target_link_libraries(tilanux-accelerators PUBLIC tilanux-wm tilanux-session tilanux-input-dbus PkgConfig::Xkbcommon)
set_target_properties(tilanux-accelerators PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland-shell STATIC
    src/wayland/protocols/DmaBufScanoutPolicy.cpp
    src/wayland/protocols/DmaBufScanoutPolicy.h
    src/wayland/protocols/XdgActivation.cpp
    src/wayland/protocols/XdgActivation.h
    src/wayland/protocols/ApplicationMenu.cpp
    src/wayland/protocols/DBusAddress.cpp
    src/wayland/protocols/DBusAddress.h
    src/wayland/protocols/GtkShell.cpp
    src/wayland/protocols/GtkShell.h
    src/wayland/protocols/MainMenu.cpp
    src/wayland/protocols/MainMenu.h
    src/wayland/protocols/XdgPositioner.cpp
    src/wayland/protocols/XdgPositioner.h
    src/wayland/protocols/XdgShell.cpp
    src/wayland/protocols/XdgShell.h
    src/wayland/protocols/StatusItem.cpp
    src/wayland/protocols/StatusItem.h
    src/wayland/protocols/WindowHints.cpp
    src/wayland/protocols/WindowHints.h
    src/wayland/protocols/WindowPlacement.cpp
    src/wayland/protocols/WindowPlacement.h
    src/wayland/protocols/SurfaceBlur.cpp
    src/wayland/protocols/SurfaceBlur.h
    src/wayland/protocols/XdgDecoration.cpp
    src/wayland/protocols/XdgDecoration.h
    src/wayland/protocols/XdgDialog.cpp
    src/wayland/protocols/XdgDialog.h
    src/wayland/protocols/XdgForeign.cpp
    src/wayland/protocols/XdgForeign.h
    src/wayland/protocols/XdgToplevelDrag.cpp
    src/wayland/protocols/XdgToplevelDrag.h
)
target_include_directories(tilanux-wayland-shell PUBLIC src)
target_link_libraries(tilanux-wayland-shell
    PUBLIC tilanux-wm tilanux-wayland tilanux-protocols tilanux-wayland-input
           tilanux-wayland-dmabuf)
set_target_properties(tilanux-wayland-shell PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland-private-shell STATIC
    src/wayland/PrivilegedClient.cpp
    src/wayland/PrivilegedClient.h
    src/wayland/ShellControlChannel.cpp
    src/wayland/ShellControlChannel.h
    src/wayland/protocols/TilanuxShell.cpp
    src/wayland/protocols/TilanuxShell.h
    src/wayland/protocols/ForeignToplevelList.cpp
    src/wayland/protocols/ForeignToplevelList.h
)
target_include_directories(tilanux-wayland-private-shell PUBLIC src)
target_link_libraries(tilanux-wayland-private-shell
    PUBLIC tilanux-wm tilanux-wayland tilanux-protocols)
set_target_properties(tilanux-wayland-private-shell PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland-dmabuf STATIC
    src/wayland/protocols/DmaBufFeedbackManager.cpp
    src/wayland/protocols/DmaBufFeedbackManager.h
    src/wayland/protocols/LinuxDmaBuf.cpp
    src/wayland/protocols/LinuxDmaBuf.h
    src/wayland/protocols/LinuxDRMSyncobj.cpp
    src/wayland/protocols/LinuxDRMSyncobj.h
)
target_include_directories(tilanux-wayland-dmabuf PUBLIC src)
target_link_libraries(tilanux-wayland-dmabuf
    PUBLIC tilanux-compositor-core tilanux-wayland tilanux-protocols tilanux-sync
    PRIVATE PkgConfig::Libdrm)
set_property(TARGET tilanux-wayland-dmabuf PROPERTY POSITION_INDEPENDENT_CODE ON)

set(TILANUX_SHADER_NAMES
    color_vertex_shader color_fragment_shader
    texture_vertex_shader texture_fragment_shader
    blur_fragment_shader blur_mask_fragment_shader glass_fragment_shader
    external_fragment_shader external_extension
    rounded_clip clipped_precision clipped_main)
set(TILANUX_SHADER_FILES)
foreach(name IN LISTS TILANUX_SHADER_NAMES)
    list(APPEND TILANUX_SHADER_FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/${name}.glsl")
endforeach()
set(TILANUX_SHADER_HEADER "${CMAKE_CURRENT_BINARY_DIR}/render_shaders.h")
add_custom_command(OUTPUT "${TILANUX_SHADER_HEADER}"
    COMMAND ${CMAKE_COMMAND}
        "-DOUTPUT=${TILANUX_SHADER_HEADER}"
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders"
        "-DSHADERS=${TILANUX_SHADER_NAMES}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/src/render/shaders/embed.cmake"
    DEPENDS ${TILANUX_SHADER_FILES} src/render/shaders/embed.cmake
    VERBATIM)
add_library(tilanux-render STATIC
    "${TILANUX_SHADER_HEADER}"
    src/render/EGLRenderer.cpp
    src/render/EGLRenderer.h
    src/render/EGLContext.cpp
    src/render/EGLContext.h
    src/render/EGLRenderTarget.cpp
    src/render/EGLRenderTarget.h
    src/render/EGLFence.cpp
    src/render/EGLFence.h
    src/render/GPUTimer.cpp
    src/render/GPUTimer.h
    src/render/EGLDmaBufImporter.cpp
    src/render/EGLDmaBufImporter.h
    src/render/GLTexture.cpp
    src/render/GLTexture.h
    src/render/GLProgram.cpp
    src/render/GLProgram.h
    src/render/GLRenderPass.cpp
    src/render/GLRenderPass.h
    src/render/BackdropFilter.cpp
    src/render/BackdropFilter.h
    src/render/DropShadow.cpp
    src/render/DropShadow.h
    src/render/GaussianKernel.cpp
    src/render/GaussianKernel.h
    src/render/ColorTransform.h
    src/render/Texture.h
)
target_include_directories(tilanux-render PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(tilanux-render
    PUBLIC tilanux-scene PkgConfig::Egl PkgConfig::GlesV2
    PRIVATE PkgConfig::Gbm PkgConfig::Libdrm
)
set_target_properties(tilanux-render PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-backend STATIC
    src/backend/drm/AmdgpuBoost.cpp
    src/backend/drm/AmdgpuBoost.h
    src/backend/drm/DRMCommitCoordinator.cpp
    src/backend/drm/DRMCommitCoordinator.h
    src/backend/drm/DRMConfigurationPlanner.cpp
    src/backend/drm/DRMConfigurationPlanner.h
    src/backend/drm/DRMModeFallbackPlanner.cpp
    src/backend/drm/DRMModeFallbackPlanner.h
    src/backend/drm/DRMMultiDevicePlanner.cpp
    src/backend/drm/DRMMultiDevicePlanner.h
    src/backend/drm/DRMHotplugMonitor.cpp
    src/backend/drm/DRMHotplugMonitor.h
    src/backend/session/Session.h
    src/backend/session/LibseatSession.cpp
    src/backend/session/LibseatSession.h
    src/backend/drm/DRMBackend.cpp
    src/backend/drm/DRMBackend.h
    src/backend/drm/DRMDeviceApi.h
    src/backend/drm/DRMDevice.cpp
    src/backend/drm/DRMDevice.h
    src/backend/drm/DRMPlane.cpp
    src/backend/drm/DRMPlane.h
    src/backend/drm/PlaneAssignment.cpp
    src/backend/drm/PlaneAssignment.h
    src/backend/drm/DRMCursor.cpp
    src/backend/drm/DRMCursor.h
    src/backend/drm/ScanoutController.cpp
    src/backend/drm/ScanoutController.h
    src/backend/drm/DRMFramebuffer.cpp
    src/backend/drm/DRMFramebuffer.h
    src/backend/drm/DRMOutput.cpp
    src/backend/drm/DRMOutput.h
    src/backend/drm/DRMProperties.cpp
    src/backend/drm/DRMProperties.h
    src/backend/drm/DRMSelection.cpp
    src/backend/drm/DRMSelection.h
    src/backend/drm/GPUBoostPolicy.cpp
    src/backend/drm/GPUBoostPolicy.h
    src/backend/input/LibinputBackend.cpp
    src/backend/input/LibinputBackend.h
    src/backend/input/TouchpadContacts.cpp
    src/backend/input/TouchpadContacts.h
)
target_link_libraries(tilanux-backend
    PUBLIC tilanux-core tilanux-render tilanux-input tilanux-mouse-settings PkgConfig::Libdrm
    PRIVATE PkgConfig::Libseat PkgConfig::Gbm PkgConfig::Libinput PkgConfig::Libudev
)
set_target_properties(tilanux-backend PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-output-scheduler STATIC src/render/OutputScheduler.cpp)
target_include_directories(tilanux-output-scheduler PUBLIC src)
target_link_libraries(tilanux-backend PUBLIC tilanux-output-scheduler)

add_library(tilanux-display-runtime STATIC src/display/DisplayRuntime.cpp)
target_link_libraries(tilanux-display-runtime PUBLIC tilanux-backend tilanux-wayland-shell
    tilanux-wm tilanux-display tilanux-wayland-input tilanux-cursor)
add_library(tilanux-embedded-ui STATIC
    src/embedded/SurfaceHost.cpp src/embedded/SurfaceHost.h
    src/embedded/CompositorColors.cpp src/embedded/CompositorColors.h)
target_include_directories(tilanux-embedded-ui PUBLIC src)
target_link_libraries(tilanux-embedded-ui PUBLIC Tilanux::UI tilanux-render)

# The motion wallpaper's wire protocol and media profile, shared by the
# compositor and its decoding helper; nothing here links a media library.
add_library(tilanux-motion-protocol STATIC
    src/media/MotionProfile.cpp
    src/media/MotionProfile.h
    src/media/MotionProtocol.cpp
    src/media/MotionProtocol.h)
target_include_directories(tilanux-motion-protocol PUBLIC src)
set_target_properties(tilanux-motion-protocol PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The helper that decodes a motion wallpaper in a process of its own, with the
# system's GStreamer (LGPL-2.1-or-later) and its VA-API plugin.
pkg_check_modules(MotionGStreamer REQUIRED IMPORTED_TARGET
    gstreamer-1.0>=1.24 gstreamer-app-1.0 gstreamer-video-1.0>=1.24 gstreamer-allocators-1.0
    gstreamer-pbutils-1.0)
add_library(tilanux-motion-pipeline STATIC
    src/media/MotionPipeline.cpp
    src/media/MotionPipeline.h)
target_link_libraries(tilanux-motion-pipeline PUBLIC tilanux-motion-protocol PkgConfig::MotionGStreamer)
add_executable(tilanux-motion-decoder src/media/MotionDecoderMain.cpp)
target_link_libraries(tilanux-motion-decoder PRIVATE tilanux-motion-pipeline)
install(TARGETS tilanux-motion-decoder RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

find_library(PAM_LIBRARY pam REQUIRED)
add_executable(tilanux-auth-helper src/auth/AuthHelper.cpp)
target_link_libraries(tilanux-auth-helper PRIVATE ${PAM_LIBRARY})
install(TARGETS tilanux-auth-helper RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
# Fedora/RHEL use authselect's system-auth rather than Debian's common-*.
set(_tilanux_pam_default "${CMAKE_CURRENT_SOURCE_DIR}/data/tilanux-auth")
if(EXISTS "/etc/pam.d/system-auth" AND NOT EXISTS "/etc/pam.d/common-auth")
    set(_tilanux_pam_default "${CMAKE_CURRENT_SOURCE_DIR}/data/tilanux-auth-fedora")
endif()
set(TILANUX_PAM_CONFIG "${_tilanux_pam_default}" CACHE FILEPATH
    "PAM service file for Tilanux lock-screen authentication")
install(FILES "${TILANUX_PAM_CONFIG}"
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d RENAME tilanux-auth)
# The fingerprint half runs beside tilanux-auth; it carries pam_fprintd alone.
set(_tilanux_pam_fingerprint_default
    "${CMAKE_CURRENT_SOURCE_DIR}/data/tilanux-auth-fingerprint")
if(EXISTS "/etc/pam.d/system-auth" AND NOT EXISTS "/etc/pam.d/common-auth")
    set(_tilanux_pam_fingerprint_default
        "${CMAKE_CURRENT_SOURCE_DIR}/data/tilanux-auth-fingerprint-fedora")
endif()
set(TILANUX_PAM_FINGERPRINT_CONFIG "${_tilanux_pam_fingerprint_default}" CACHE FILEPATH
    "PAM service file for Tilanux fingerprint unlock")
install(FILES "${TILANUX_PAM_FINGERPRINT_CONFIG}"
        DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d RENAME tilanux-auth-fingerprint)
add_library(tilanux-auth STATIC
    src/auth/AuthStatus.cpp src/auth/AuthStatus.h
    src/auth/AuthUI.cpp src/auth/AuthUI.h
    src/auth/AuthView.cpp src/auth/AuthView.h
    src/auth/AuthController.cpp src/auth/AuthController.h src/auth/AuthBackend.h
    src/auth/PamBackend.cpp src/auth/PamBackend.h
    src/auth/GreetdBackend.cpp src/auth/GreetdBackend.h
    src/auth/LoginSessions.cpp src/auth/LoginSessions.h)
target_include_directories(tilanux-auth PUBLIC src)
# The menu bar's items and backdrop rules come from the shell's libraries,
# defined further down.
find_package(TilanuxClients REQUIRED COMPONENTS accounts)
target_link_libraries(tilanux-auth PUBLIC tilanux-session tilanux-embedded-ui
    tilanux-shell-bar-items tilanux-shell-wallpaper PRIVATE PkgConfig::TitleText Tilanux::AccountsClient)
target_compile_definitions(tilanux-auth PRIVATE
    TILANUX_AUTH_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-auth-helper")

add_library(tilanux-switcher STATIC
    src/switcher/ApplicationInfo.cpp src/switcher/ApplicationInfo.h
    src/switcher/SwitcherView.cpp src/switcher/SwitcherView.h)
target_include_directories(tilanux-switcher PUBLIC src)
target_link_libraries(tilanux-switcher PUBLIC tilanux-wm tilanux-decoration tilanux-scene
    tilanux-embedded-ui)

add_library(tilanux-shell STATIC
    ${TILANUX_SHELLS_DIR}/Shell.cpp ${TILANUX_SHELLS_DIR}/Shell.h
    ${TILANUX_SHELLS_DIR}/ShellData.cpp ${TILANUX_SHELLS_DIR}/ShellData.h
    ${TILANUX_SHELLS_DIR}/ShellDrag.cpp ${TILANUX_SHELLS_DIR}/ShellDrag.h
    ${TILANUX_SHELLS_DIR}/ShellHost.cpp ${TILANUX_SHELLS_DIR}/ShellHost.h
    ${TILANUX_SHELLS_DIR}/ShellInput.cpp ${TILANUX_SHELLS_DIR}/ShellInput.h
    ${TILANUX_SHELLS_DIR}/ShellTextInput.cpp ${TILANUX_SHELLS_DIR}/ShellTextInput.h
    ${TILANUX_SHELLS_DIR}/ShellWindow.cpp ${TILANUX_SHELLS_DIR}/ShellWindow.h
    ${TILANUX_SHELLS_DIR}/WindowRenderer.cpp ${TILANUX_SHELLS_DIR}/WindowRenderer.h)
target_include_directories(tilanux-shell PUBLIC src)
target_link_libraries(tilanux-shell PUBLIC tilanux-wm tilanux-input tilanux-display
    tilanux-decoration tilanux-embedded-ui tilanux-shell-common PRIVATE tilanux-wayland-shell)
target_compile_definitions(tilanux-shell PRIVATE
    TILANUX_SHELL_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/tilanux-compositor/shell")
install(DIRECTORY data/shell/ DESTINATION ${CMAKE_INSTALL_DATADIR}/tilanux-compositor/shell)

add_library(tilanux-headless STATIC
    src/backend/headless/HeadlessBackend.cpp
    src/backend/headless/HeadlessBackend.h
)
target_include_directories(tilanux-headless PUBLIC src)
target_link_libraries(tilanux-headless PUBLIC tilanux-compositor-core)
set_target_properties(tilanux-headless PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(tilanux-wayland-globals STATIC
    src/wayland/ProtocolGlobals.cpp
    src/wayland/ProtocolGlobals.h
    src/wayland/protocols/TilanuxComputerControl.cpp
    src/wayland/protocols/TilanuxComputerControl.h
)
target_include_directories(tilanux-wayland-globals PUBLIC src)
target_link_libraries(tilanux-wayland-globals
    PUBLIC tilanux-wayland tilanux-compositor-core tilanux-wayland-input
           tilanux-wayland-shell tilanux-wayland-private-shell tilanux-wm
           tilanux-input tilanux-input-method-settings tilanux-computer-control
)
set_target_properties(tilanux-wayland-globals PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_executable(tilanux-compositor
    src/Main.cpp
    src/core/CompositorOptions.cpp
    src/core/CompositorOptions.h
    src/core/ComputerControlEnvironment.cpp
    src/core/ComputerControlEnvironment.h
    src/core/CompositorShell.cpp
    src/core/CompositorShell.h
)
target_link_libraries(tilanux-compositor PRIVATE tilanux-display-runtime
    tilanux-auth tilanux-switcher tilanux-shell tilanux-wayland-globals tilanux-headless)
target_compile_definitions(tilanux-compositor PRIVATE
    TILANUX_PORTAL_BACKEND="${CMAKE_INSTALL_FULL_LIBEXECDIR}/xdg-desktop-portal-tilanux"
    TILANUX_SCREEN_RECORDER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-screenrecorder")
target_link_libraries(tilanux-compositor
    PRIVATE tilanux-wayland tilanux-compositor-core tilanux-backend tilanux-scene
            tilanux-input tilanux-wayland-input tilanux-wm
            tilanux-wayland-shell tilanux-decoration tilanux-wayland-dmabuf
            tilanux-wayland-private-shell tilanux-display-ipc tilanux-input-method-settings
            tilanux-keyboard-settings tilanux-accelerators)

pkg_check_modules(WaylandCaptureClient REQUIRED IMPORTED_TARGET wayland-client)
add_executable(tilanux-screenshot src/tools/Screenshot.cpp)
target_link_libraries(tilanux-screenshot PRIVATE PkgConfig::WaylandCaptureClient Tilanux::Foundation)

add_executable(tilanux-displayctl src/tools/DisplayCtl.cpp)
target_link_libraries(tilanux-displayctl PRIVATE tilanux-display-ipc Tilanux::Foundation)

option(TILANUX_ENABLE_XWAYLAND "Build the native Xwayland frontend" ON)
if(TILANUX_ENABLE_XWAYLAND)
    find_package(Threads REQUIRED)
    pkg_check_modules(Xcb REQUIRED IMPORTED_TARGET xcb xcb-composite xcb-xfixes xcb-shape xcb-sync)
    tilanux_wayland_protocol(xwayland-shell-v1
        ${WAYLAND_PROTOCOLS_DATADIR}/staging/xwayland-shell/xwayland-shell-v1.xml)
    tilanux_wayland_protocol(xwayland-keyboard-grab-unstable-v1
        ${WAYLAND_PROTOCOLS_DATADIR}/unstable/xwayland-keyboard-grab/xwayland-keyboard-grab-unstable-v1.xml)
    add_library(tilanux-xwayland STATIC
        src/xwayland/SurfaceAssociation.cpp
        src/xwayland/XWaylandShell.cpp
        src/xwayland/XWaylandKeyboardGrab.cpp
        src/xwayland/XWaylandServer.cpp
        src/xwayland/Xwm.cpp
        src/xwayland/SelectionBridge.cpp
        src/xwayland/DndBridge.cpp
        ${xwayland-shell-v1_SOURCES}
        ${xwayland-keyboard-grab-unstable-v1_SOURCES})
    target_include_directories(tilanux-xwayland PUBLIC src ${TILANUX_PROTOCOL_DIR})
    target_link_libraries(tilanux-xwayland PUBLIC tilanux-wayland-private-shell tilanux-cursor PkgConfig::Xcb
        Threads::Threads Tilanux::Foundation)
    target_link_libraries(tilanux-compositor PRIVATE tilanux-xwayland)
    target_compile_definitions(tilanux-compositor PRIVATE TILANUX_ENABLE_XWAYLAND)
    install(FILES ${WAYLAND_PROTOCOLS_DATADIR}/staging/xwayland-shell/xwayland-shell-v1.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tilanux-compositor)
endif()

install(TARGETS tilanux-compositor tilanux-displayctl tilanux-screenshot RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES
    ${TILANUX_PRIVATE_PROTOCOL_DIR}/input-method-unstable-v2.xml
    ${TILANUX_PROTOCOLS}/virtual-keyboard-unstable-v1.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tilanux-compositor)
install(FILES LICENSE LICENSE.chromium LICENSE.sommelier DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/tilanux-compositor)
install(FILES ${DISPLAY_CONFIG_XML} DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/interfaces)
tilanux_add_translations(tilanux-compositor SOURCES ../../Shells src/auth src/wm/overview
    DESKTOP_FILES data/tilanux-screenshot.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-screenshot.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

target_link_libraries(tilanux-wayland-input PUBLIC tilanux-protocols)

add_library(tilanux-cursor STATIC src/cursor/Theme.cpp src/cursor/Cursor.cpp
    src/cursor/OutputCursorRouter.cpp src/cursor/OutputCursorRouter.h)
target_include_directories(tilanux-cursor PUBLIC src)
target_sources(tilanux-cursor PRIVATE src/cursor/Preferences.cpp src/cursor/Preferences.h)
target_link_libraries(tilanux-cursor PUBLIC tilanux-input tilanux-display Tilanux::UI)
target_link_libraries(tilanux-compositor PRIVATE tilanux-cursor)

include(${TILANUX_SHELLS_DIR}/backends.cmake)
include(${TILANUX_SHELLS_DIR}/components.cmake)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
