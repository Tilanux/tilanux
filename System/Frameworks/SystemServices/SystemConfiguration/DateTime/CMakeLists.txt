tilanux_add_client(timedate TARGET TimeDateClient
    SOURCES TimeDate.cpp
    HEADERS TimeDate.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
