find_package(TitaniumClients REQUIRED COMPONENTS appearance)
target_link_libraries(settings-core PUBLIC Titanium::AppearanceClient)
