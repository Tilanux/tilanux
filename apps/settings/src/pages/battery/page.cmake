find_package(TitaniumClients REQUIRED COMPONENTS upower)
target_link_libraries(settings-core PUBLIC Titanium::UPowerClient)
