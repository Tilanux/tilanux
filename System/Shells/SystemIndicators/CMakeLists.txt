# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

# Battery, brightness, Wi-Fi, device usage, VPN notices, media players, power
# actions and the status notifier tray.
add_library(tilanux-shell-system-status STATIC
    Battery.cpp
    Battery.h
    Brightness.cpp
    Brightness.h
    DeviceUsage.cpp
    DeviceUsage.h
    Mpris.cpp
    Mpris.h
    PowerActions.cpp
    PowerActions.h
    ServiceOwner.h
    StatusNotifierItem.cpp
    StatusNotifierItem.h
    StatusNotifierWatcher.cpp
    StatusNotifierWatcher.h
    SystemTrayModel.cpp
    SystemTrayModel.h
    VpnNotifier.cpp
    VpnNotifier.h
    WirelessStatus.cpp
    WirelessStatus.h
)
# DeviceUsage reads microphone and camera use from PipeWire itself.
pkg_check_modules(SystemStatusPipeWire REQUIRED IMPORTED_TARGET libpipewire-0.3)
target_link_libraries(tilanux-shell-system-status PUBLIC tilanux-shell-menu-items Tilanux::UPowerClient
    Tilanux::PowerProfilesClient Tilanux::NetworkManagerClient PRIVATE PkgConfig::SystemStatusPipeWire)

# The status items drawn in the menu bar.
add_library(tilanux-shell-status-items STATIC
    StatusIcon.cpp
    StatusIcon.h
    StatusItemsView.cpp
    StatusItemsView.h
    SystemTrayView.cpp
    SystemTrayView.h
)
target_link_libraries(tilanux-shell-status-items PUBLIC tilanux-shell-system-status)

add_library(tilanux-shell-control-center STATIC
    controlcenter/ControlCenter.cpp
    controlcenter/ControlCenter.h
    controlcenter/ControlCenterServices.h
    controlcenter/ControlCenterView.cpp
    controlcenter/ControlCenterView.h
    controlcenter/LevelSlider.cpp
    controlcenter/LevelSlider.h
    controlcenter/PanelStyle.cpp
    controlcenter/PanelStyle.h
    controlcenter/PowerDialog.cpp
    controlcenter/PowerDialog.h
    controlcenter/SessionServices.cpp
    controlcenter/SessionServices.h
    controlcenter/StatusPanel.cpp
    controlcenter/StatusPanel.h
    controlcenter/Tiles.cpp
    controlcenter/Tiles.h
)
target_link_libraries(tilanux-shell-control-center PUBLIC tilanux-shell-hosting tilanux-shell-on-screen-display
    tilanux-shell-menu-bar-model tilanux-shell-notifications Tilanux::NetworkManagerClient Tilanux::BluezClient
    Tilanux::AudioClient)
