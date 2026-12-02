find_package(TilanuxClients REQUIRED COMPONENTS bluez)
target_link_libraries(settings-core PUBLIC Tilanux::BluezClient)
