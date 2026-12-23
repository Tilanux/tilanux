find_package(TilanuxClients REQUIRED COMPONENTS appearance powerprofiles)
add_library(tilanux-shell-wallpaper STATIC
    ${TILANUX_SHELLS_DIR}/wallpaper/BarBackdrop.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/BarBackdrop.h
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionDecoder.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionDecoder.h
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionPlaybackPolicy.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionPlaybackPolicy.h
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionWallpaper.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/MotionWallpaper.h
    ${TILANUX_SHELLS_DIR}/wallpaper/PlaybackClock.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/PlaybackClock.h
    ${TILANUX_SHELLS_DIR}/wallpaper/Wallpaper.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/Wallpaper.h
    ${TILANUX_SHELLS_DIR}/wallpaper/WallpaperCache.cpp
    ${TILANUX_SHELLS_DIR}/wallpaper/WallpaperCache.h
)
target_link_libraries(tilanux-shell-wallpaper PUBLIC tilanux-shell Tilanux::AppearanceClient
    tilanux-motion-protocol PRIVATE Tilanux::PowerProfilesClient PkgConfig::Libdrm)
target_compile_definitions(tilanux-shell-wallpaper PRIVATE
    TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder")

add_library(tilanux-shell-osd STATIC
    ${TILANUX_SHELLS_DIR}/osd/LevelTrack.cpp
    ${TILANUX_SHELLS_DIR}/osd/LevelTrack.h
    ${TILANUX_SHELLS_DIR}/osd/OSD.cpp
    ${TILANUX_SHELLS_DIR}/osd/OSD.h
    ${TILANUX_SHELLS_DIR}/osd/OSDLevels.cpp
)
target_link_libraries(tilanux-shell-osd PUBLIC tilanux-shell tilanux-shell-menubar
    Tilanux::AudioClient)

add_library(tilanux-shell-dock-view STATIC
    ${TILANUX_SHELLS_DIR}/dock/DockIcon.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockIcon.h
    ${TILANUX_SHELLS_DIR}/dock/DockMagnification.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockMagnification.h
    ${TILANUX_SHELLS_DIR}/dock/DockMetrics.h
    ${TILANUX_SHELLS_DIR}/dock/DockPresentation.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockPresentation.h
    ${TILANUX_SHELLS_DIR}/dock/DockTooltip.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockTooltip.h
    ${TILANUX_SHELLS_DIR}/dock/DockWindow.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockWindow.h
    ${TILANUX_SHELLS_DIR}/dock/DockWindowInteraction.cpp
    ${TILANUX_SHELLS_DIR}/dock/DockWindowLayout.cpp
)
target_link_libraries(tilanux-shell-dock-view PUBLIC tilanux-shell tilanux-shell-dock)

add_library(tilanux-shell-clipboard-view STATIC
    ${TILANUX_SHELLS_DIR}/clipboard/ClipboardPicker.cpp
    ${TILANUX_SHELLS_DIR}/clipboard/ClipboardPicker.h
    ${TILANUX_SHELLS_DIR}/clipboard/ClipboardPickerView.cpp
    ${TILANUX_SHELLS_DIR}/clipboard/ClipboardPickerView.h
)
target_link_libraries(tilanux-shell-clipboard-view PUBLIC tilanux-shell tilanux-shell-clipboard)

add_library(tilanux-shell-notresponding STATIC
    ${TILANUX_SHELLS_DIR}/notresponding/NotRespondingSheets.cpp
    ${TILANUX_SHELLS_DIR}/notresponding/NotRespondingSheets.h
)
target_link_libraries(tilanux-shell-notresponding PUBLIC tilanux-shell)
add_library(tilanux-shell-screenshot STATIC
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureClipboard.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureClipboard.h
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureNotifier.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureNotifier.h
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureOverlay.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureOverlay.h
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureSettings.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureSettings.h
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureToolbar.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/CaptureToolbar.h
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenCapture.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenCapture.h
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenGrabber.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenGrabber.h
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenRecording.cpp
    ${TILANUX_SHELLS_DIR}/screenshot/ScreenRecording.h
)
target_link_libraries(tilanux-shell-screenshot PUBLIC tilanux-shell tilanux-shell-common
    tilanux-wayland tilanux-wayland-private-shell Tilanux::AudioClient)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez)
add_library(tilanux-shell-secrets STATIC
    ${TILANUX_SHELLS_DIR}/secrets/BluetoothPairingDialog.cpp
    ${TILANUX_SHELLS_DIR}/secrets/BluetoothPairingDialog.h
    ${TILANUX_SHELLS_DIR}/secrets/NetworkDialogs.cpp
    ${TILANUX_SHELLS_DIR}/secrets/NetworkDialogs.h
    ${TILANUX_SHELLS_DIR}/secrets/NetworkSecretAgent.cpp
    ${TILANUX_SHELLS_DIR}/secrets/NetworkSecretAgent.h
    ${TILANUX_SHELLS_DIR}/secrets/SecretDialog.cpp
    ${TILANUX_SHELLS_DIR}/secrets/SecretDialog.h
    ${TILANUX_SHELLS_DIR}/secrets/SecretPrompts.cpp
    ${TILANUX_SHELLS_DIR}/secrets/SecretPrompts.h
    ${TILANUX_SHELLS_DIR}/secrets/SecretStore.cpp
    ${TILANUX_SHELLS_DIR}/secrets/SecretStore.h
    ${TILANUX_SHELLS_DIR}/secrets/VpnSecretFields.cpp
    ${TILANUX_SHELLS_DIR}/secrets/VpnSecretFields.h
)
target_link_libraries(tilanux-shell-secrets PUBLIC tilanux-shell
    Tilanux::NetworkManagerClient Tilanux::BluezClient)
add_library(tilanux-shell-notification-view STATIC
    ${TILANUX_SHELLS_DIR}/notification/NotificationCard.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationCard.h
    ${TILANUX_SHELLS_DIR}/notification/NotificationCentre.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationCentre.h
    ${TILANUX_SHELLS_DIR}/notification/NotificationControls.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationControls.h
    ${TILANUX_SHELLS_DIR}/notification/NotificationMotion.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationMotion.h
    ${TILANUX_SHELLS_DIR}/notification/NotificationPopups.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationPopups.h
    ${TILANUX_SHELLS_DIR}/notification/NotificationUI.cpp
    ${TILANUX_SHELLS_DIR}/notification/NotificationUI.h
)
target_link_libraries(tilanux-shell-notification-view PUBLIC tilanux-shell tilanux-shell-notification)
add_library(tilanux-shell-launchpad-view STATIC
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadCell.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadCell.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadFolderView.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadFolderView.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadMetrics.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadMetrics.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadPageIndicator.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadPageIndicator.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadSearchField.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadSearchField.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadTween.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadView.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadView.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadWallpaper.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadWallpaper.h
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadWindow.cpp
    ${TILANUX_SHELLS_DIR}/launchpad/LaunchpadWindow.h
)
target_link_libraries(tilanux-shell-launchpad-view PUBLIC tilanux-shell tilanux-shell-launchpad
    tilanux-shell-wallpaper)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez audio)
add_library(tilanux-shell-controlcenter STATIC
    ${TILANUX_SHELLS_DIR}/controlcenter/ControlCenter.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/ControlCenter.h
    ${TILANUX_SHELLS_DIR}/controlcenter/ControlCenterServices.h
    ${TILANUX_SHELLS_DIR}/controlcenter/ControlCenterView.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/ControlCenterView.h
    ${TILANUX_SHELLS_DIR}/controlcenter/LevelSlider.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/LevelSlider.h
    ${TILANUX_SHELLS_DIR}/controlcenter/PanelStyle.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/PanelStyle.h
    ${TILANUX_SHELLS_DIR}/controlcenter/PowerDialog.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/PowerDialog.h
    ${TILANUX_SHELLS_DIR}/controlcenter/SessionServices.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/SessionServices.h
    ${TILANUX_SHELLS_DIR}/controlcenter/StatusPanel.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/StatusPanel.h
    ${TILANUX_SHELLS_DIR}/controlcenter/Tiles.cpp
    ${TILANUX_SHELLS_DIR}/controlcenter/Tiles.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarPanels.h
)
target_link_libraries(tilanux-shell-controlcenter PUBLIC tilanux-shell tilanux-shell-osd
    tilanux-shell-menubar tilanux-shell-notification Tilanux::NetworkManagerClient
    Tilanux::BluezClient Tilanux::AudioClient)
add_library(tilanux-shell-bar-items STATIC
    ${TILANUX_SHELLS_DIR}/menubar/BarItem.cpp
    ${TILANUX_SHELLS_DIR}/menubar/BarItem.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarPanels.h
    ${TILANUX_SHELLS_DIR}/menubar/StatusIcon.cpp
    ${TILANUX_SHELLS_DIR}/menubar/StatusIcon.h
)
target_link_libraries(tilanux-shell-bar-items PUBLIC tilanux-shell tilanux-shell-menubar)
find_package(TilanuxClients REQUIRED COMPONENTS appearance)
add_library(tilanux-shell-menubar-view STATIC
    ${TILANUX_SHELLS_DIR}/menubar/MenuPopup.cpp
    ${TILANUX_SHELLS_DIR}/menubar/MenuPopup.h
    ${TILANUX_SHELLS_DIR}/menubar/DeviceUsage.cpp
    ${TILANUX_SHELLS_DIR}/menubar/DeviceUsage.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarBackdrop.cpp
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarBackdrop.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarAppMenus.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarPanels.h
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarWindow.cpp
    ${TILANUX_SHELLS_DIR}/menubar/MenuBarWindow.h
    ${TILANUX_SHELLS_DIR}/menubar/StatusItemsView.cpp
    ${TILANUX_SHELLS_DIR}/menubar/StatusItemsView.h
    ${TILANUX_SHELLS_DIR}/menubar/SystemTrayView.cpp
    ${TILANUX_SHELLS_DIR}/menubar/SystemTrayView.h
)
target_link_libraries(tilanux-shell-menubar-view PUBLIC tilanux-shell tilanux-shell-bar-items
    tilanux-shell-menubar tilanux-shell-wallpaper Tilanux::AudioClient)
include(${TILANUX_SHELLS_DIR}/menubar/app_menus.cmake)

add_library(tilanux-shell-composition STATIC
    ${TILANUX_SHELLS_DIR}/composition/ShellComposition.cpp
    ${TILANUX_SHELLS_DIR}/composition/InstallationShell.cpp
    ${TILANUX_SHELLS_DIR}/composition/ShellComposition.h
    ${TILANUX_SHELLS_DIR}/composition/DesktopShell.cpp
    ${TILANUX_SHELLS_DIR}/composition/DesktopShell.h)
target_link_libraries(tilanux-shell-composition PUBLIC tilanux-shell PRIVATE
    tilanux-shell-wallpaper
    tilanux-shell-osd
    tilanux-shell-dock-view
    tilanux-shell-clipboard-view
    tilanux-shell-notresponding
    tilanux-shell-screenshot
    tilanux-shell-secrets
    tilanux-shell-notification-view
    tilanux-shell-launchpad-view
    tilanux-shell-controlcenter
    tilanux-shell-app-menus
    tilanux-shell-menubar-view)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-composition)
