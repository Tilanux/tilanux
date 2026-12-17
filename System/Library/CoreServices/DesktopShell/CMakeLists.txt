# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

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

# The motion wallpaper's wire protocol and media profile, shared by the
# compositor and its decoding helper; nothing here links a media library.
add_library(tilanux-motion-protocol STATIC
    src/media/MotionProfile.cpp
    src/media/MotionProfile.h
    src/media/MotionProtocol.cpp
    src/media/MotionProtocol.h)
target_include_directories(tilanux-motion-protocol PUBLIC src)
target_link_libraries(tilanux-motion-protocol PUBLIC tilanux-core)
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
find_package(TilanuxClients REQUIRED COMPONENTS accounts powerprofiles)
target_link_libraries(tilanux-auth PUBLIC tilanux-session tilanux-embedded-ui
    tilanux-status-items PRIVATE PkgConfig::TitleText Tilanux::AccountsClient Tilanux::PowerProfilesClient)
target_compile_definitions(tilanux-auth PRIVATE
    TILANUX_AUTH_HELPER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-auth-helper")

add_library(tilanux-switcher STATIC
    src/switcher/ApplicationInfo.cpp src/switcher/ApplicationInfo.h
    src/switcher/SwitcherView.cpp src/switcher/SwitcherView.h)
target_include_directories(tilanux-switcher PUBLIC src)
target_link_libraries(tilanux-switcher PUBLIC tilanux-wm tilanux-decoration tilanux-scene
    tilanux-embedded-ui)

add_library(tilanux-desktop STATIC
    src/shell/Shell.cpp src/shell/Shell.h
    src/shell/ShellDrag.cpp src/shell/ShellDrag.h
    src/shell/ShellHost.cpp src/shell/ShellHost.h
    src/shell/ShellInput.cpp src/shell/ShellInput.h
    src/shell/ShellTextInput.cpp src/shell/ShellTextInput.h
    src/shell/ShellWindow.cpp src/shell/ShellWindow.h
    src/shell/WindowRenderer.cpp src/shell/WindowRenderer.h)
target_include_directories(tilanux-desktop PUBLIC src)
target_link_libraries(tilanux-desktop PUBLIC tilanux-wm tilanux-input tilanux-display
    tilanux-decoration tilanux-embedded-ui tilanux-desktop-common PRIVATE tilanux-wayland-shell)
install(DIRECTORY data/shell/ DESTINATION ${CMAKE_INSTALL_DATADIR}/tilanux-compositor/shell)

add_library(tilanux-desktop-shell STATIC
    src/core/CompositorOptions.cpp
    src/core/CompositorOptions.h
    src/core/ComputerControlEnvironment.cpp
    src/core/ComputerControlEnvironment.h
    src/DesktopComposition.cpp
    src/DesktopComposition.h
)
target_include_directories(tilanux-desktop-shell PUBLIC src)
target_link_libraries(tilanux-desktop-shell PUBLIC tilanux-window-server
    tilanux-auth tilanux-session PRIVATE tilanux-switcher tilanux-desktop tilanux-headless tilanux-accelerators)
target_compile_definitions(tilanux-desktop-shell PRIVATE
    TILANUX_PORTAL_BACKEND="${CMAKE_INSTALL_FULL_LIBEXECDIR}/xdg-desktop-portal-tilanux"
    TILANUX_SCREEN_RECORDER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-screenrecorder")
if(TILANUX_ENABLE_XWAYLAND)
    target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-xwayland)
    target_compile_definitions(tilanux-desktop-shell PRIVATE TILANUX_ENABLE_XWAYLAND)
endif()

include(src/shell/backends.cmake)
include(src/shell/components.cmake)

add_executable(tilanux-compositor src/Main.cpp)
target_link_libraries(tilanux-compositor PRIVATE tilanux-desktop-shell)
set_target_properties(tilanux-compositor PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

pkg_check_modules(WaylandCaptureClient REQUIRED IMPORTED_TARGET wayland-client)
add_executable(tilanux-screenshot src/Screenshot.cpp)
target_link_libraries(tilanux-screenshot PRIVATE PkgConfig::WaylandCaptureClient Tilanux::Foundation)

install(TARGETS tilanux-compositor tilanux-screenshot RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
tilanux_add_translations(tilanux-compositor SOURCES src/shell src/auth ../WindowServer/src/wm/overview ../WindowServer/src/embedded/status
    DESKTOP_FILES data/tilanux-screenshot.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-screenshot.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
