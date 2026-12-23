find_package(TilanuxClients REQUIRED COMPONENTS accounts)

add_library(tilanux-shell-app-menus STATIC
    ${TILANUX_SHELLS_DIR}/menubar/AppMenusModel.cpp
    ${TILANUX_SHELLS_DIR}/menubar/AppMenusModel.h
    ${TILANUX_SHELLS_DIR}/menubar/AppMenusView.cpp
    ${TILANUX_SHELLS_DIR}/menubar/AppMenusView.h
)
target_link_libraries(tilanux-shell-app-menus PUBLIC tilanux-shell tilanux-shell-menubar
    tilanux-shell-menubar-view Tilanux::AccountsClient)
