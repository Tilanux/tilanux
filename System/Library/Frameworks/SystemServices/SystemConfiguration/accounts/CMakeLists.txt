tilanux_add_client(accounts TARGET AccountsClient
    SOURCES AccountPicture.cpp AccountsManager.cpp UserAccount.cpp
    HEADERS AccountPicture.h AccountsManager.h UserAccount.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
