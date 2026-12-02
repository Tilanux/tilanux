find_package(TitaniumClients REQUIRED COMPONENTS packagekit)
target_link_libraries(settings-core PUBLIC Titanium::PackageKitClient)
