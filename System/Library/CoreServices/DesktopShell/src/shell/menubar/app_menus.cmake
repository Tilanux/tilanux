find_package(TilanuxClients REQUIRED COMPONENTS accounts)

add_library(tilanux-desktop-app-menus STATIC
    src/shell/menubar/AppMenusModel.cpp
    src/shell/menubar/AppMenusModel.h
    src/shell/menubar/AppMenusView.cpp
    src/shell/menubar/AppMenusView.h
)
target_link_libraries(tilanux-desktop-app-menus PUBLIC tilanux-desktop tilanux-desktop-menubar
    tilanux-desktop-menubar-view Tilanux::AccountsClient)
target_link_libraries(tilanux-desktop-shell PRIVATE tilanux-desktop-app-menus)
