# crypt(3) hashes new passwords; it is private to the client, not its API.
find_library(ACCOUNTS_CRYPT_LIBRARY crypt REQUIRED)

tilanux_add_client(accounts TARGET AccountsClient
    SOURCES AccountPicture.cpp AccountValidation.cpp AccountsManager.cpp PasswordHash.cpp UserAccount.cpp
    HEADERS AccountPicture.h AccountValidation.h AccountsManager.h PasswordHash.h UserAccount.h
    PRIVATE_LIBRARIES ${ACCOUNTS_CRYPT_LIBRARY}
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
