find_package(TilanuxClients REQUIRED COMPONENTS appearance)
target_link_libraries(settings-core PUBLIC Tilanux::AppearanceClient)
