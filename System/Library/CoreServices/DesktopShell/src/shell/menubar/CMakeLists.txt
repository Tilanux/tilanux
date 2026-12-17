add_library(tilanux-desktop-menubar STATIC
    AppMenuRegistrar.cpp
    AppMenuRegistrar.h
    ApplicationMenu.cpp
    ApplicationMenu.h
    Brightness.cpp
    Brightness.h
    ClockFormat.cpp
    ClockFormat.h
    DBusMenu.cpp
    DBusMenu.h
    GtkMenu.cpp
    GtkMenu.h
    GtkSettings.cpp
    GtkSettings.h
    Mpris.cpp
    Mpris.h
    PowerActions.cpp
    PowerActions.h
    MenuBar.cpp
    MenuBar.h
    StatusNotifierItem.cpp
    StatusNotifierItem.h
    StatusNotifierWatcher.cpp
    StatusNotifierWatcher.h
    SystemTrayModel.cpp
    SystemTrayModel.h
    VpnNotifier.cpp
    VpnNotifier.h
)
target_link_libraries(tilanux-desktop-menubar PUBLIC tilanux-desktop-common Tilanux::UPowerClient
    Tilanux::PowerProfilesClient Tilanux::NetworkManagerClient)
