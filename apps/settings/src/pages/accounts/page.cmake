find_package(TitaniumClients REQUIRED COMPONENTS accounts)
find_library(SETTINGS_CRYPT_LIBRARY crypt REQUIRED)
target_link_libraries(settings-core PUBLIC Titanium::AccountsClient ${SETTINGS_CRYPT_LIBRARY})
