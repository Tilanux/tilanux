find_package(TilanuxClients REQUIRED COMPONENTS upower)
target_link_libraries(settings-core PUBLIC Tilanux::UPowerClient)
