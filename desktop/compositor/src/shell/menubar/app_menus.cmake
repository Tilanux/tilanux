find_package(TitaniumClients REQUIRED COMPONENTS accounts)

add_library(titanium-shell-app-menus STATIC
    src/shell/menubar/app_menus_model.cpp
    src/shell/menubar/app_menus_model.h
    src/shell/menubar/app_menus_view.cpp
    src/shell/menubar/app_menus_view.h
)
target_link_libraries(titanium-shell-app-menus PUBLIC titanium-shell titanium-shell-menubar
    titanium-shell-menubar-view Titanium::AccountsClient)
target_link_libraries(titanium-compositor PRIVATE titanium-shell-app-menus)
