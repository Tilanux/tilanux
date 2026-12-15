find_package(TilanuxClients REQUIRED COMPONENTS packagekit)
target_link_libraries(settings-core PUBLIC Tilanux::PackageKitClient)
