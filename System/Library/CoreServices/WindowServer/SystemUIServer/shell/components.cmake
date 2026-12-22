find_package(TilanuxClients REQUIRED COMPONENTS appearance powerprofiles)
add_library(tilanux-shell-wallpaper STATIC
    SystemUIServer/shell/wallpaper/BarBackdrop.cpp
    SystemUIServer/shell/wallpaper/BarBackdrop.h
    SystemUIServer/shell/wallpaper/MotionDecoder.cpp
    SystemUIServer/shell/wallpaper/MotionDecoder.h
    SystemUIServer/shell/wallpaper/MotionPlaybackPolicy.cpp
    SystemUIServer/shell/wallpaper/MotionPlaybackPolicy.h
    SystemUIServer/shell/wallpaper/MotionWallpaper.cpp
    SystemUIServer/shell/wallpaper/MotionWallpaper.h
    SystemUIServer/shell/wallpaper/PlaybackClock.cpp
    SystemUIServer/shell/wallpaper/PlaybackClock.h
    SystemUIServer/shell/wallpaper/Wallpaper.cpp
    SystemUIServer/shell/wallpaper/Wallpaper.h
    SystemUIServer/shell/wallpaper/WallpaperCache.cpp
    SystemUIServer/shell/wallpaper/WallpaperCache.h
)
target_link_libraries(tilanux-shell-wallpaper PUBLIC tilanux-shell Tilanux::AppearanceClient
    tilanux-motion-protocol PRIVATE Tilanux::PowerProfilesClient PkgConfig::Libdrm)
target_compile_definitions(tilanux-shell-wallpaper PRIVATE
    TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder")

add_library(tilanux-shell-osd STATIC
    SystemUIServer/shell/osd/LevelTrack.cpp
    SystemUIServer/shell/osd/LevelTrack.h
    SystemUIServer/shell/osd/OSD.cpp
    SystemUIServer/shell/osd/OSD.h
    SystemUIServer/shell/osd/OSDLevels.cpp
)
target_link_libraries(tilanux-shell-osd PUBLIC tilanux-shell tilanux-shell-menubar
    Tilanux::AudioClient)

add_library(tilanux-shell-dock-view STATIC
    SystemUIServer/shell/dock/DockIcon.cpp
    SystemUIServer/shell/dock/DockIcon.h
    SystemUIServer/shell/dock/DockMagnification.cpp
    SystemUIServer/shell/dock/DockMagnification.h
    SystemUIServer/shell/dock/DockMetrics.h
    SystemUIServer/shell/dock/DockPresentation.cpp
    SystemUIServer/shell/dock/DockPresentation.h
    SystemUIServer/shell/dock/DockTooltip.cpp
    SystemUIServer/shell/dock/DockTooltip.h
    SystemUIServer/shell/dock/DockWindow.cpp
    SystemUIServer/shell/dock/DockWindow.h
    SystemUIServer/shell/dock/DockWindowInteraction.cpp
    SystemUIServer/shell/dock/DockWindowLayout.cpp
)
target_link_libraries(tilanux-shell-dock-view PUBLIC tilanux-shell tilanux-shell-dock)

add_library(tilanux-shell-clipboard-view STATIC
    SystemUIServer/shell/clipboard/ClipboardPicker.cpp
    SystemUIServer/shell/clipboard/ClipboardPicker.h
    SystemUIServer/shell/clipboard/ClipboardPickerView.cpp
    SystemUIServer/shell/clipboard/ClipboardPickerView.h
)
target_link_libraries(tilanux-shell-clipboard-view PUBLIC tilanux-shell tilanux-shell-clipboard)

add_library(tilanux-shell-notresponding STATIC
    SystemUIServer/shell/notresponding/NotRespondingSheets.cpp
    SystemUIServer/shell/notresponding/NotRespondingSheets.h
)
target_link_libraries(tilanux-shell-notresponding PUBLIC tilanux-shell)
add_library(tilanux-shell-screenshot STATIC
    SystemUIServer/shell/screenshot/CaptureClipboard.cpp
    SystemUIServer/shell/screenshot/CaptureClipboard.h
    SystemUIServer/shell/screenshot/CaptureNotifier.cpp
    SystemUIServer/shell/screenshot/CaptureNotifier.h
    SystemUIServer/shell/screenshot/CaptureOverlay.cpp
    SystemUIServer/shell/screenshot/CaptureOverlay.h
    SystemUIServer/shell/screenshot/CaptureSettings.cpp
    SystemUIServer/shell/screenshot/CaptureSettings.h
    SystemUIServer/shell/screenshot/CaptureToolbar.cpp
    SystemUIServer/shell/screenshot/CaptureToolbar.h
    SystemUIServer/shell/screenshot/ScreenCapture.cpp
    SystemUIServer/shell/screenshot/ScreenCapture.h
    SystemUIServer/shell/screenshot/ScreenGrabber.cpp
    SystemUIServer/shell/screenshot/ScreenGrabber.h
    SystemUIServer/shell/screenshot/ScreenRecording.cpp
    SystemUIServer/shell/screenshot/ScreenRecording.h
)
target_link_libraries(tilanux-shell-screenshot PUBLIC tilanux-shell tilanux-shell-common
    tilanux-wayland tilanux-wayland-private-shell Tilanux::AudioClient)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez)
add_library(tilanux-shell-secrets STATIC
    SystemUIServer/shell/secrets/BluetoothPairingDialog.cpp
    SystemUIServer/shell/secrets/BluetoothPairingDialog.h
    SystemUIServer/shell/secrets/NetworkDialogs.cpp
    SystemUIServer/shell/secrets/NetworkDialogs.h
    SystemUIServer/shell/secrets/NetworkSecretAgent.cpp
    SystemUIServer/shell/secrets/NetworkSecretAgent.h
    SystemUIServer/shell/secrets/SecretDialog.cpp
    SystemUIServer/shell/secrets/SecretDialog.h
    SystemUIServer/shell/secrets/SecretPrompts.cpp
    SystemUIServer/shell/secrets/SecretPrompts.h
    SystemUIServer/shell/secrets/SecretStore.cpp
    SystemUIServer/shell/secrets/SecretStore.h
    SystemUIServer/shell/secrets/VpnSecretFields.cpp
    SystemUIServer/shell/secrets/VpnSecretFields.h
)
target_link_libraries(tilanux-shell-secrets PUBLIC tilanux-shell
    Tilanux::NetworkManagerClient Tilanux::BluezClient)
add_library(tilanux-shell-notification-view STATIC
    SystemUIServer/shell/notification/NotificationCard.cpp
    SystemUIServer/shell/notification/NotificationCard.h
    SystemUIServer/shell/notification/NotificationCentre.cpp
    SystemUIServer/shell/notification/NotificationCentre.h
    SystemUIServer/shell/notification/NotificationControls.cpp
    SystemUIServer/shell/notification/NotificationControls.h
    SystemUIServer/shell/notification/NotificationMotion.cpp
    SystemUIServer/shell/notification/NotificationMotion.h
    SystemUIServer/shell/notification/NotificationPopups.cpp
    SystemUIServer/shell/notification/NotificationPopups.h
    SystemUIServer/shell/notification/NotificationUI.cpp
    SystemUIServer/shell/notification/NotificationUI.h
)
target_link_libraries(tilanux-shell-notification-view PUBLIC tilanux-shell tilanux-shell-notification)
add_library(tilanux-shell-launchpad-view STATIC
    SystemUIServer/shell/launchpad/LaunchpadCell.cpp
    SystemUIServer/shell/launchpad/LaunchpadCell.h
    SystemUIServer/shell/launchpad/LaunchpadFolderView.cpp
    SystemUIServer/shell/launchpad/LaunchpadFolderView.h
    SystemUIServer/shell/launchpad/LaunchpadMetrics.cpp
    SystemUIServer/shell/launchpad/LaunchpadMetrics.h
    SystemUIServer/shell/launchpad/LaunchpadPageIndicator.cpp
    SystemUIServer/shell/launchpad/LaunchpadPageIndicator.h
    SystemUIServer/shell/launchpad/LaunchpadSearchField.cpp
    SystemUIServer/shell/launchpad/LaunchpadSearchField.h
    SystemUIServer/shell/launchpad/LaunchpadTween.h
    SystemUIServer/shell/launchpad/LaunchpadView.cpp
    SystemUIServer/shell/launchpad/LaunchpadView.h
    SystemUIServer/shell/launchpad/LaunchpadWallpaper.cpp
    SystemUIServer/shell/launchpad/LaunchpadWallpaper.h
    SystemUIServer/shell/launchpad/LaunchpadWindow.cpp
    SystemUIServer/shell/launchpad/LaunchpadWindow.h
)
target_link_libraries(tilanux-shell-launchpad-view PUBLIC tilanux-shell tilanux-shell-launchpad
    tilanux-shell-wallpaper)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez audio)
add_library(tilanux-shell-controlcenter STATIC
    SystemUIServer/shell/controlcenter/ControlCenter.cpp
    SystemUIServer/shell/controlcenter/ControlCenter.h
    SystemUIServer/shell/controlcenter/ControlCenterServices.h
    SystemUIServer/shell/controlcenter/ControlCenterView.cpp
    SystemUIServer/shell/controlcenter/ControlCenterView.h
    SystemUIServer/shell/controlcenter/LevelSlider.cpp
    SystemUIServer/shell/controlcenter/LevelSlider.h
    SystemUIServer/shell/controlcenter/PanelStyle.cpp
    SystemUIServer/shell/controlcenter/PanelStyle.h
    SystemUIServer/shell/controlcenter/PowerDialog.cpp
    SystemUIServer/shell/controlcenter/PowerDialog.h
    SystemUIServer/shell/controlcenter/SessionServices.cpp
    SystemUIServer/shell/controlcenter/SessionServices.h
    SystemUIServer/shell/controlcenter/StatusPanel.cpp
    SystemUIServer/shell/controlcenter/StatusPanel.h
    SystemUIServer/shell/controlcenter/Tiles.cpp
    SystemUIServer/shell/controlcenter/Tiles.h
    SystemUIServer/shell/menubar/MenuBarPanels.h
)
target_link_libraries(tilanux-shell-controlcenter PUBLIC tilanux-shell tilanux-shell-osd
    tilanux-shell-menubar tilanux-shell-notification Tilanux::NetworkManagerClient
    Tilanux::BluezClient Tilanux::AudioClient)
add_library(tilanux-shell-bar-items STATIC
    SystemUIServer/shell/menubar/BarItem.cpp
    SystemUIServer/shell/menubar/BarItem.h
    SystemUIServer/shell/menubar/MenuBarPanels.h
    SystemUIServer/shell/menubar/StatusIcon.cpp
    SystemUIServer/shell/menubar/StatusIcon.h
)
target_link_libraries(tilanux-shell-bar-items PUBLIC tilanux-shell tilanux-shell-menubar)
find_package(TilanuxClients REQUIRED COMPONENTS appearance)
add_library(tilanux-shell-menubar-view STATIC
    SystemUIServer/shell/menubar/MenuPopup.cpp
    SystemUIServer/shell/menubar/MenuPopup.h
    SystemUIServer/shell/menubar/DeviceUsage.cpp
    SystemUIServer/shell/menubar/DeviceUsage.h
    SystemUIServer/shell/menubar/MenuBarBackdrop.cpp
    SystemUIServer/shell/menubar/MenuBarBackdrop.h
    SystemUIServer/shell/menubar/MenuBarAppMenus.h
    SystemUIServer/shell/menubar/MenuBarPanels.h
    SystemUIServer/shell/menubar/MenuBarWindow.cpp
    SystemUIServer/shell/menubar/MenuBarWindow.h
    SystemUIServer/shell/menubar/StatusItemsView.cpp
    SystemUIServer/shell/menubar/StatusItemsView.h
    SystemUIServer/shell/menubar/SystemTrayView.cpp
    SystemUIServer/shell/menubar/SystemTrayView.h
)
target_link_libraries(tilanux-shell-menubar-view PUBLIC tilanux-shell tilanux-shell-bar-items
    tilanux-shell-menubar tilanux-shell-wallpaper Tilanux::AudioClient)
include(SystemUIServer/shell/menubar/app_menus.cmake)

add_library(tilanux-shell-composition STATIC
    SystemUIServer/shell/composition/ShellComposition.cpp
    SystemUIServer/shell/composition/InstallationShell.cpp
    SystemUIServer/shell/composition/ShellComposition.h
    SystemUIServer/shell/composition/DesktopShell.cpp
    SystemUIServer/shell/composition/DesktopShell.h)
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
