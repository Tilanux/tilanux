find_package(TilanuxClients REQUIRED COMPONENTS accounts)
# Password hashing lives in the Accounts client now; the page links no crypt.
target_link_libraries(settings-core PUBLIC Tilanux::AccountsClient)
