find_package(TilanuxClients REQUIRED COMPONENTS display)
target_link_libraries(settings-core PUBLIC Tilanux::DisplayClient)
