tilanux_add_client(display TARGET DisplayClient
    SOURCES
        DisplayClient.cpp
        NightLight.cpp
        OutputModel.cpp
        Screen.cpp
    HEADERS
        DisplayClient.h
        DisplayTypes.h
        NightLight.h
        OutputModel.h
        Screen.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
