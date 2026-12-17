add_library(tilanux-desktop-notification STATIC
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
target_link_libraries(tilanux-desktop-notification PUBLIC tilanux-desktop-common)
