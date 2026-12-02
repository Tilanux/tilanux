find_package(TilanuxClients REQUIRED COMPONENTS upower powerprofiles)
target_link_libraries(settings-core PUBLIC Tilanux::UPowerClient Tilanux::PowerProfilesClient)
