tilanux_add_client(locale TARGET LocaleClient
    SOURCES Locale.cpp
    HEADERS Locale.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
