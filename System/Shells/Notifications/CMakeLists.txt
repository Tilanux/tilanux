# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-notifications STATIC
    Notification.cpp
    Notification.h
    NotificationImages.cpp
    NotificationImages.h
    NotificationModels.cpp
    NotificationModels.h
    NotificationServer.cpp
    NotificationServer.h
    NotificationSettings.cpp
    NotificationSettings.h
    Notifications.cpp
    Notifications.h
)
target_link_libraries(tilanux-shell-notifications PUBLIC tilanux-shell-hosting)

add_library(tilanux-shell-notifications-view STATIC
    NotificationCard.cpp
    NotificationCard.h
    NotificationCentre.cpp
    NotificationCentre.h
    NotificationControls.cpp
    NotificationControls.h
    NotificationMotion.cpp
    NotificationMotion.h
    NotificationPopups.cpp
    NotificationPopups.h
    NotificationUI.cpp
    NotificationUI.h
)
# NotificationUI provides the bar's notification centre panel (MenuBarPanels).
target_link_libraries(tilanux-shell-notifications-view PUBLIC tilanux-shell-hosting tilanux-shell-notifications
    tilanux-shell-menu-items)
