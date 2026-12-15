find_package(TilanuxClients REQUIRED COMPONENTS accounts)

add_library(tilanux-shell-app-menus STATIC
    SystemUIServer/shell/menubar/AppMenusModel.cpp
    SystemUIServer/shell/menubar/AppMenusModel.h
    SystemUIServer/shell/menubar/AppMenusView.cpp
    SystemUIServer/shell/menubar/AppMenusView.h
)
target_link_libraries(tilanux-shell-app-menus PUBLIC tilanux-shell tilanux-shell-menubar
    tilanux-shell-menubar-view Tilanux::AccountsClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-app-menus)
