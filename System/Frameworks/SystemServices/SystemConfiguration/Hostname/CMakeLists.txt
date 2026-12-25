tilanux_add_client(hostname TARGET HostnameClient
    SOURCES Hostname.cpp
    HEADERS Hostname.h
    LIBRARIES Tilanux::AccountsClient
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
