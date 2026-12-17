find_package(TilanuxClients REQUIRED COMPONENTS appearance powerprofiles)
add_library(tilanux-desktop-wallpaper STATIC
    src/shell/wallpaper/MotionDecoder.cpp
    src/shell/wallpaper/MotionDecoder.h
    src/shell/wallpaper/MotionPlaybackPolicy.cpp
    src/shell/wallpaper/MotionPlaybackPolicy.h
    src/shell/wallpaper/MotionWallpaper.cpp
    src/shell/wallpaper/MotionWallpaper.h
    src/shell/wallpaper/PlaybackClock.cpp
    src/shell/wallpaper/PlaybackClock.h
    src/shell/wallpaper/Wallpaper.cpp
    src/shell/wallpaper/Wallpaper.h
    src/shell/wallpaper/WallpaperCache.cpp
    src/shell/wallpaper/WallpaperCache.h
)
target_link_libraries(tilanux-desktop-wallpaper PUBLIC tilanux-desktop Tilanux::AppearanceClient
    tilanux-motion-protocol PRIVATE Tilanux::PowerProfilesClient PkgConfig::Libdrm)
target_compile_definitions(tilanux-desktop-wallpaper PRIVATE
    TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder")
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-wallpaper)

add_library(tilanux-desktop-osd STATIC
    src/shell/osd/LevelTrack.cpp
    src/shell/osd/LevelTrack.h
    src/shell/osd/OSD.cpp
    src/shell/osd/OSD.h
    src/shell/osd/OSDLevels.cpp
)
target_link_libraries(tilanux-desktop-osd PUBLIC tilanux-desktop tilanux-desktop-menubar
    Tilanux::AudioClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-osd)

add_library(tilanux-desktop-dock-view STATIC
    src/shell/dock/DockIcon.cpp
    src/shell/dock/DockIcon.h
    src/shell/dock/DockMagnification.cpp
    src/shell/dock/DockMagnification.h
    src/shell/dock/DockMetrics.h
    src/shell/dock/DockPresentation.cpp
    src/shell/dock/DockPresentation.h
    src/shell/dock/DockTooltip.cpp
    src/shell/dock/DockTooltip.h
    src/shell/dock/DockWindow.cpp
    src/shell/dock/DockWindow.h
    src/shell/dock/DockWindowInteraction.cpp
    src/shell/dock/DockWindowLayout.cpp
)
target_link_libraries(tilanux-desktop-dock-view PUBLIC tilanux-desktop tilanux-desktop-dock)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-dock-view)

add_library(tilanux-desktop-clipboard-view STATIC
    src/shell/clipboard/ClipboardPicker.cpp
    src/shell/clipboard/ClipboardPicker.h
    src/shell/clipboard/ClipboardPickerView.cpp
    src/shell/clipboard/ClipboardPickerView.h
)
target_link_libraries(tilanux-desktop-clipboard-view PUBLIC tilanux-desktop tilanux-desktop-clipboard)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-clipboard-view)

add_library(tilanux-desktop-notresponding STATIC
    src/shell/notresponding/NotRespondingSheets.cpp
    src/shell/notresponding/NotRespondingSheets.h
)
target_link_libraries(tilanux-desktop-notresponding PUBLIC tilanux-desktop)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-notresponding)
add_library(tilanux-desktop-screenshot STATIC
    src/shell/screenshot/CaptureClipboard.cpp
    src/shell/screenshot/CaptureClipboard.h
    src/shell/screenshot/CaptureNotifier.cpp
    src/shell/screenshot/CaptureNotifier.h
    src/shell/screenshot/CaptureOverlay.cpp
    src/shell/screenshot/CaptureOverlay.h
    src/shell/screenshot/CaptureSettings.cpp
    src/shell/screenshot/CaptureSettings.h
    src/shell/screenshot/CaptureToolbar.cpp
    src/shell/screenshot/CaptureToolbar.h
    src/shell/screenshot/ScreenCapture.cpp
    src/shell/screenshot/ScreenCapture.h
    src/shell/screenshot/ScreenGrabber.cpp
    src/shell/screenshot/ScreenGrabber.h
    src/shell/screenshot/ScreenRecording.cpp
    src/shell/screenshot/ScreenRecording.h
)
target_link_libraries(tilanux-desktop-screenshot PUBLIC tilanux-desktop tilanux-desktop-common
    tilanux-wayland tilanux-wayland-private-shell Tilanux::AudioClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-screenshot)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez)
add_library(tilanux-desktop-secrets STATIC
    src/shell/secrets/BluetoothPairingDialog.cpp
    src/shell/secrets/BluetoothPairingDialog.h
    src/shell/secrets/NetworkDialogs.cpp
    src/shell/secrets/NetworkDialogs.h
    src/shell/secrets/NetworkSecretAgent.cpp
    src/shell/secrets/NetworkSecretAgent.h
    src/shell/secrets/SecretDialog.cpp
    src/shell/secrets/SecretDialog.h
    src/shell/secrets/SecretPrompts.cpp
    src/shell/secrets/SecretPrompts.h
    src/shell/secrets/SecretStore.cpp
    src/shell/secrets/SecretStore.h
    src/shell/secrets/VpnSecretFields.cpp
    src/shell/secrets/VpnSecretFields.h
)
target_link_libraries(tilanux-desktop-secrets PUBLIC tilanux-desktop
    Tilanux::NetworkManagerClient Tilanux::BluezClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-secrets)
add_library(tilanux-desktop-notification-view STATIC
    src/shell/notification/NotificationCard.cpp
    src/shell/notification/NotificationCard.h
    src/shell/notification/NotificationCentre.cpp
    src/shell/notification/NotificationCentre.h
    src/shell/notification/NotificationControls.cpp
    src/shell/notification/NotificationControls.h
    src/shell/notification/NotificationMotion.cpp
    src/shell/notification/NotificationMotion.h
    src/shell/notification/NotificationPopups.cpp
    src/shell/notification/NotificationPopups.h
    src/shell/notification/NotificationUI.cpp
    src/shell/notification/NotificationUI.h
)
target_link_libraries(tilanux-desktop-notification-view PUBLIC tilanux-desktop tilanux-desktop-notification)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-notification-view)
add_library(tilanux-desktop-launchpad-view STATIC
    src/shell/launchpad/LaunchpadCell.cpp
    src/shell/launchpad/LaunchpadCell.h
    src/shell/launchpad/LaunchpadFolderView.cpp
    src/shell/launchpad/LaunchpadFolderView.h
    src/shell/launchpad/LaunchpadMetrics.cpp
    src/shell/launchpad/LaunchpadMetrics.h
    src/shell/launchpad/LaunchpadPageIndicator.cpp
    src/shell/launchpad/LaunchpadPageIndicator.h
    src/shell/launchpad/LaunchpadSearchField.cpp
    src/shell/launchpad/LaunchpadSearchField.h
    src/shell/launchpad/LaunchpadTween.h
    src/shell/launchpad/LaunchpadView.cpp
    src/shell/launchpad/LaunchpadView.h
    src/shell/launchpad/LaunchpadWallpaper.cpp
    src/shell/launchpad/LaunchpadWallpaper.h
    src/shell/launchpad/LaunchpadWindow.cpp
    src/shell/launchpad/LaunchpadWindow.h
)
target_link_libraries(tilanux-desktop-launchpad-view PUBLIC tilanux-desktop tilanux-desktop-launchpad
    tilanux-desktop-wallpaper)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-launchpad-view)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez audio)
add_library(tilanux-desktop-controlcenter STATIC
    src/shell/controlcenter/ControlCenter.cpp
    src/shell/controlcenter/ControlCenter.h
    src/shell/controlcenter/ControlCenterServices.h
    src/shell/controlcenter/ControlCenterView.cpp
    src/shell/controlcenter/ControlCenterView.h
    src/shell/controlcenter/LevelSlider.cpp
    src/shell/controlcenter/LevelSlider.h
    src/shell/controlcenter/PanelStyle.cpp
    src/shell/controlcenter/PanelStyle.h
    src/shell/controlcenter/PowerDialog.cpp
    src/shell/controlcenter/PowerDialog.h
    src/shell/controlcenter/SessionServices.cpp
    src/shell/controlcenter/SessionServices.h
    src/shell/controlcenter/StatusPanel.cpp
    src/shell/controlcenter/StatusPanel.h
    src/shell/controlcenter/Tiles.cpp
    src/shell/controlcenter/Tiles.h
)
target_link_libraries(tilanux-desktop-controlcenter PUBLIC tilanux-desktop tilanux-desktop-osd
    tilanux-desktop-menubar tilanux-desktop-notification Tilanux::NetworkManagerClient
    Tilanux::BluezClient Tilanux::AudioClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-controlcenter)
find_package(TilanuxClients REQUIRED COMPONENTS appearance)
add_library(tilanux-desktop-menubar-view STATIC
    src/shell/menubar/MenuPopup.cpp
    src/shell/menubar/MenuPopup.h
    src/shell/menubar/DeviceUsage.cpp
    src/shell/menubar/DeviceUsage.h
    src/shell/menubar/MenuBarBackdrop.cpp
    src/shell/menubar/MenuBarBackdrop.h
    src/shell/menubar/MenuBarAppMenus.h
    src/shell/menubar/MenuBarWindow.cpp
    src/shell/menubar/MenuBarWindow.h
    src/shell/menubar/StatusItemsView.cpp
    src/shell/menubar/StatusItemsView.h
    src/shell/menubar/SystemTrayView.cpp
    src/shell/menubar/SystemTrayView.h
)
target_link_libraries(tilanux-desktop-menubar-view PUBLIC tilanux-desktop tilanux-status-items
    tilanux-desktop-menubar tilanux-desktop-wallpaper Tilanux::AudioClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-menubar-view)
include(src/shell/menubar/app_menus.cmake)
