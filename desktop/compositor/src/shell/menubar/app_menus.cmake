find_package(TilanuxClients REQUIRED COMPONENTS accounts)

add_library(tilanux-shell-app-menus STATIC
    src/shell/menubar/app_menus_model.cpp
    src/shell/menubar/app_menus_model.h
    src/shell/menubar/app_menus_view.cpp
    src/shell/menubar/app_menus_view.h
)
target_link_libraries(tilanux-shell-app-menus PUBLIC tilanux-shell tilanux-shell-menubar
    tilanux-shell-menubar-view Tilanux::AccountsClient)
target_link_libraries(tilanux-compositor PRIVATE tilanux-shell-app-menus)
