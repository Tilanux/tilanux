add_library(tilanux-shell-notification STATIC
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
target_link_libraries(tilanux-shell-notification PUBLIC tilanux-shell-common)
