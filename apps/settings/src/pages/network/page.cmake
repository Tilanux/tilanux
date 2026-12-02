find_package(TilanuxClients REQUIRED COMPONENTS networkmanager)
target_link_libraries(settings-core PUBLIC Tilanux::NetworkManagerClient)
