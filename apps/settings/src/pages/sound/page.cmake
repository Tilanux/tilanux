find_package(TitaniumClients REQUIRED COMPONENTS audio)
target_link_libraries(settings-core PUBLIC Titanium::AudioClient)
