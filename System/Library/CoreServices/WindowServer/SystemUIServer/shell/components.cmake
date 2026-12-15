find_package(TilanuxClients REQUIRED COMPONENTS appearance powerprofiles)
add_library(tilanux-shell-wallpaper STATIC
    SystemUIServer/shell/wallpaper/bar_backdrop.cpp
    SystemUIServer/shell/wallpaper/bar_backdrop.h
    SystemUIServer/shell/wallpaper/motion_decoder.cpp
    SystemUIServer/shell/wallpaper/motion_decoder.h
    SystemUIServer/shell/wallpaper/motion_playback_policy.cpp
    SystemUIServer/shell/wallpaper/motion_playback_policy.h
    SystemUIServer/shell/wallpaper/motion_wallpaper.cpp
    SystemUIServer/shell/wallpaper/motion_wallpaper.h
    SystemUIServer/shell/wallpaper/playback_clock.cpp
    SystemUIServer/shell/wallpaper/playback_clock.h
    SystemUIServer/shell/wallpaper/wallpaper.cpp
    SystemUIServer/shell/wallpaper/wallpaper.h
    SystemUIServer/shell/wallpaper/wallpaper_cache.cpp
    SystemUIServer/shell/wallpaper/wallpaper_cache.h
)
target_link_libraries(tilanux-shell-wallpaper PUBLIC tilanux-shell Tilanux::AppearanceClient
    tilanux-motion-protocol PRIVATE Tilanux::PowerProfilesClient PkgConfig::Libdrm)
target_compile_definitions(tilanux-shell-wallpaper PRIVATE
    TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder")
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-wallpaper)

add_library(tilanux-shell-osd STATIC
    SystemUIServer/shell/osd/level_track.cpp
    SystemUIServer/shell/osd/level_track.h
    SystemUIServer/shell/osd/osd.cpp
    SystemUIServer/shell/osd/osd.h
    SystemUIServer/shell/osd/osd_levels.cpp
)
target_link_libraries(tilanux-shell-osd PUBLIC tilanux-shell tilanux-shell-menubar
    Tilanux::AudioClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-osd)

add_library(tilanux-shell-dock-view STATIC
    SystemUIServer/shell/dock/dock_icon.cpp
    SystemUIServer/shell/dock/dock_icon.h
    SystemUIServer/shell/dock/dock_magnification.cpp
    SystemUIServer/shell/dock/dock_magnification.h
    SystemUIServer/shell/dock/dock_metrics.h
    SystemUIServer/shell/dock/dock_presentation.cpp
    SystemUIServer/shell/dock/dock_presentation.h
    SystemUIServer/shell/dock/dock_tooltip.cpp
    SystemUIServer/shell/dock/dock_tooltip.h
    SystemUIServer/shell/dock/dock_window.cpp
    SystemUIServer/shell/dock/dock_window.h
    SystemUIServer/shell/dock/dock_window_interaction.cpp
    SystemUIServer/shell/dock/dock_window_layout.cpp
)
target_link_libraries(tilanux-shell-dock-view PUBLIC tilanux-shell tilanux-shell-dock)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-dock-view)

add_library(tilanux-shell-clipboard-view STATIC
    SystemUIServer/shell/clipboard/clipboard_picker.cpp
    SystemUIServer/shell/clipboard/clipboard_picker.h
    SystemUIServer/shell/clipboard/clipboard_picker_view.cpp
    SystemUIServer/shell/clipboard/clipboard_picker_view.h
)
target_link_libraries(tilanux-shell-clipboard-view PUBLIC tilanux-shell tilanux-shell-clipboard)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-clipboard-view)

add_library(tilanux-shell-notresponding STATIC
    SystemUIServer/shell/notresponding/not_responding_sheets.cpp
    SystemUIServer/shell/notresponding/not_responding_sheets.h
)
target_link_libraries(tilanux-shell-notresponding PUBLIC tilanux-shell)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-notresponding)
add_library(tilanux-shell-screenshot STATIC
    SystemUIServer/shell/screenshot/capture_clipboard.cpp
    SystemUIServer/shell/screenshot/capture_clipboard.h
    SystemUIServer/shell/screenshot/capture_notifier.cpp
    SystemUIServer/shell/screenshot/capture_notifier.h
    SystemUIServer/shell/screenshot/capture_overlay.cpp
    SystemUIServer/shell/screenshot/capture_overlay.h
    SystemUIServer/shell/screenshot/capture_settings.cpp
    SystemUIServer/shell/screenshot/capture_settings.h
    SystemUIServer/shell/screenshot/capture_toolbar.cpp
    SystemUIServer/shell/screenshot/capture_toolbar.h
    SystemUIServer/shell/screenshot/screen_capture.cpp
    SystemUIServer/shell/screenshot/screen_capture.h
    SystemUIServer/shell/screenshot/screen_grabber.cpp
    SystemUIServer/shell/screenshot/screen_grabber.h
    SystemUIServer/shell/screenshot/screen_recording.cpp
    SystemUIServer/shell/screenshot/screen_recording.h
)
target_link_libraries(tilanux-shell-screenshot PUBLIC tilanux-shell tilanux-shell-common
    tilanux-wayland tilanux-wayland-private-shell Tilanux::AudioClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-screenshot)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez)
add_library(tilanux-shell-secrets STATIC
    SystemUIServer/shell/secrets/bluetooth_pairing_dialog.cpp
    SystemUIServer/shell/secrets/bluetooth_pairing_dialog.h
    SystemUIServer/shell/secrets/network_dialogs.cpp
    SystemUIServer/shell/secrets/network_dialogs.h
    SystemUIServer/shell/secrets/network_secret_agent.cpp
    SystemUIServer/shell/secrets/network_secret_agent.h
    SystemUIServer/shell/secrets/secret_dialog.cpp
    SystemUIServer/shell/secrets/secret_dialog.h
    SystemUIServer/shell/secrets/secret_prompts.cpp
    SystemUIServer/shell/secrets/secret_prompts.h
    SystemUIServer/shell/secrets/secret_store.cpp
    SystemUIServer/shell/secrets/secret_store.h
    SystemUIServer/shell/secrets/vpn_secret_fields.cpp
    SystemUIServer/shell/secrets/vpn_secret_fields.h
)
target_link_libraries(tilanux-shell-secrets PUBLIC tilanux-shell
    Tilanux::NetworkManagerClient Tilanux::BluezClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-secrets)
add_library(tilanux-shell-notification-view STATIC
    SystemUIServer/shell/notification/notification_card.cpp
    SystemUIServer/shell/notification/notification_card.h
    SystemUIServer/shell/notification/notification_centre.cpp
    SystemUIServer/shell/notification/notification_centre.h
    SystemUIServer/shell/notification/notification_controls.cpp
    SystemUIServer/shell/notification/notification_controls.h
    SystemUIServer/shell/notification/notification_motion.cpp
    SystemUIServer/shell/notification/notification_motion.h
    SystemUIServer/shell/notification/notification_popups.cpp
    SystemUIServer/shell/notification/notification_popups.h
    SystemUIServer/shell/notification/notification_ui.cpp
    SystemUIServer/shell/notification/notification_ui.h
)
target_link_libraries(tilanux-shell-notification-view PUBLIC tilanux-shell tilanux-shell-notification)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-notification-view)
add_library(tilanux-shell-launchpad-view STATIC
    SystemUIServer/shell/launchpad/launchpad_cell.cpp
    SystemUIServer/shell/launchpad/launchpad_cell.h
    SystemUIServer/shell/launchpad/launchpad_folder_view.cpp
    SystemUIServer/shell/launchpad/launchpad_folder_view.h
    SystemUIServer/shell/launchpad/launchpad_metrics.cpp
    SystemUIServer/shell/launchpad/launchpad_metrics.h
    SystemUIServer/shell/launchpad/launchpad_page_indicator.cpp
    SystemUIServer/shell/launchpad/launchpad_page_indicator.h
    SystemUIServer/shell/launchpad/launchpad_search_field.cpp
    SystemUIServer/shell/launchpad/launchpad_search_field.h
    SystemUIServer/shell/launchpad/launchpad_tween.h
    SystemUIServer/shell/launchpad/launchpad_view.cpp
    SystemUIServer/shell/launchpad/launchpad_view.h
    SystemUIServer/shell/launchpad/launchpad_wallpaper.cpp
    SystemUIServer/shell/launchpad/launchpad_wallpaper.h
    SystemUIServer/shell/launchpad/launchpad_window.cpp
    SystemUIServer/shell/launchpad/launchpad_window.h
)
target_link_libraries(tilanux-shell-launchpad-view PUBLIC tilanux-shell tilanux-shell-launchpad
    tilanux-shell-wallpaper)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-launchpad-view)
find_package(TilanuxClients REQUIRED COMPONENTS networkmanager bluez audio)
add_library(tilanux-shell-controlcenter STATIC
    SystemUIServer/shell/controlcenter/control_center.cpp
    SystemUIServer/shell/controlcenter/control_center.h
    SystemUIServer/shell/controlcenter/control_center_services.h
    SystemUIServer/shell/controlcenter/control_center_view.cpp
    SystemUIServer/shell/controlcenter/control_center_view.h
    SystemUIServer/shell/controlcenter/level_slider.cpp
    SystemUIServer/shell/controlcenter/level_slider.h
    SystemUIServer/shell/controlcenter/panel_style.cpp
    SystemUIServer/shell/controlcenter/panel_style.h
    SystemUIServer/shell/controlcenter/power_dialog.cpp
    SystemUIServer/shell/controlcenter/power_dialog.h
    SystemUIServer/shell/controlcenter/session_services.cpp
    SystemUIServer/shell/controlcenter/session_services.h
    SystemUIServer/shell/controlcenter/status_panel.cpp
    SystemUIServer/shell/controlcenter/status_panel.h
    SystemUIServer/shell/controlcenter/tiles.cpp
    SystemUIServer/shell/controlcenter/tiles.h
    SystemUIServer/shell/menubar/menu_bar_panels.h
)
target_link_libraries(tilanux-shell-controlcenter PUBLIC tilanux-shell tilanux-shell-osd
    tilanux-shell-menubar tilanux-shell-notification Tilanux::NetworkManagerClient
    Tilanux::BluezClient Tilanux::AudioClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-controlcenter)
add_library(tilanux-shell-bar-items STATIC
    SystemUIServer/shell/menubar/bar_item.cpp
    SystemUIServer/shell/menubar/bar_item.h
    SystemUIServer/shell/menubar/menu_bar_panels.h
    SystemUIServer/shell/menubar/status_icon.cpp
    SystemUIServer/shell/menubar/status_icon.h
)
target_link_libraries(tilanux-shell-bar-items PUBLIC tilanux-shell tilanux-shell-menubar)
find_package(TilanuxClients REQUIRED COMPONENTS appearance)
add_library(tilanux-shell-menubar-view STATIC
    SystemUIServer/shell/menubar/menu_popup.cpp
    SystemUIServer/shell/menubar/menu_popup.h
    SystemUIServer/shell/menubar/device_usage.cpp
    SystemUIServer/shell/menubar/device_usage.h
    SystemUIServer/shell/menubar/menu_bar_backdrop.cpp
    SystemUIServer/shell/menubar/menu_bar_backdrop.h
    SystemUIServer/shell/menubar/menu_bar_app_menus.h
    SystemUIServer/shell/menubar/menu_bar_panels.h
    SystemUIServer/shell/menubar/menu_bar_window.cpp
    SystemUIServer/shell/menubar/menu_bar_window.h
    SystemUIServer/shell/menubar/status_items_view.cpp
    SystemUIServer/shell/menubar/status_items_view.h
    SystemUIServer/shell/menubar/system_tray_view.cpp
    SystemUIServer/shell/menubar/system_tray_view.h
)
target_link_libraries(tilanux-shell-menubar-view PUBLIC tilanux-shell tilanux-shell-bar-items
    tilanux-shell-menubar tilanux-shell-wallpaper Tilanux::AudioClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-menubar-view)
include(SystemUIServer/shell/menubar/app_menus.cmake)
