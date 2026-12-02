find_package(TitaniumClients REQUIRED COMPONENTS display)
target_link_libraries(settings-core PUBLIC Titanium::DisplayClient)
