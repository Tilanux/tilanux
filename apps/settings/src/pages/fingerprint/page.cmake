find_package(TitaniumClients REQUIRED COMPONENTS fprint)
target_link_libraries(settings-core PUBLIC Titanium::FprintClient)
