# crypt(3) hashes new passwords; it is private to the client, not its API.
find_library(ACCOUNTS_CRYPT_LIBRARY crypt REQUIRED)
tilanux_add_client(accounts TARGET AccountsClient
    SOURCES AccountPicture.cpp AccountValidation.cpp AccountsManager.cpp PasswordHash.cpp UserAccount.cpp
    HEADERS AccountPicture.h AccountValidation.h AccountsManager.h PasswordHash.h UserAccount.h
    PRIVATE_LIBRARIES ${ACCOUNTS_CRYPT_LIBRARY}
)
# The AccountsService vendor extension behind UserAccount::setInitialDarkMode
# and readInitialDarkMode. AccountsService reads it through a link
# accountsservice/interfaces/<name> -> ../../dbus-1/interfaces/<name>, which
# the package makes (debian/tilanux-framework.links).
install(FILES org.tilanux.Accounts.InitialAppearance.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/interfaces)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
