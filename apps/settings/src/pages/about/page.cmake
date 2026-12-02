find_package(TitaniumClients REQUIRED COMPONENTS bluez)
target_link_libraries(settings-core PUBLIC Titanium::BluezClient)
