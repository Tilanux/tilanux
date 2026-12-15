find_package(TilanuxClients REQUIRED COMPONENTS audio)
target_link_libraries(settings-core PUBLIC Tilanux::AudioClient)
