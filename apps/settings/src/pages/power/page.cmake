find_package(TitaniumClients REQUIRED COMPONENTS upower powerprofiles)
target_link_libraries(settings-core PUBLIC Titanium::UPowerClient Titanium::PowerProfilesClient)
