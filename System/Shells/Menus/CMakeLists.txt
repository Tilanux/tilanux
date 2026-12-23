# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# The menu bar is built in layers, so the status items it hosts can draw on its
# items and popups: menu-items below SystemIndicators' status, the menu bar's
# model and window above it.

# Bar items, panel interfaces, popups and D-Bus menu import.
add_library(tilanux-shell-menu-items STATIC
    BarItem.cpp
    BarItem.h
    DBusMenu.cpp
    DBusMenu.h
    MenuBarPanels.h
    MenuPopup.cpp
    MenuPopup.h
)
target_link_libraries(tilanux-shell-menu-items PUBLIC tilanux-shell-hosting)

# org.tilanux.MenuBar, application menu registration and import, GTK settings
# and the clock format.
add_library(tilanux-shell-menu-bar-model STATIC
    AppMenuRegistrar.cpp
    AppMenuRegistrar.h
    ApplicationMenu.cpp
    ApplicationMenu.h
    ClockFormat.cpp
    ClockFormat.h
    GtkMenu.cpp
    GtkMenu.h
    GtkSettings.cpp
    GtkSettings.h
    MenuBar.cpp
    MenuBar.h
)
target_link_libraries(tilanux-shell-menu-bar-model PUBLIC tilanux-shell-menu-items tilanux-shell-system-status
    Tilanux::UPowerClient Tilanux::PowerProfilesClient)

add_library(tilanux-shell-menu-bar STATIC
    MenuBarAppMenus.h
    MenuBarBackdrop.cpp
    MenuBarBackdrop.h
    MenuBarWindow.cpp
    MenuBarWindow.h
)
target_link_libraries(tilanux-shell-menu-bar PUBLIC tilanux-shell-menu-bar-model tilanux-shell-status-items
    tilanux-shell-wallpaper Tilanux::AudioClient)

add_library(tilanux-shell-app-menus STATIC
    AppMenusModel.cpp
    AppMenusModel.h
    AppMenusView.cpp
    AppMenusView.h
)
target_link_libraries(tilanux-shell-app-menus PUBLIC tilanux-shell-menu-bar Tilanux::AccountsClient)
