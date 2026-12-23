tilanux_add_client(upower TARGET UPowerClient
    SOURCES BatteryStatus.cpp Device.cpp
    HEADERS BatteryStatus.h Device.h
)
tilanux_add_client(powerprofiles TARGET PowerProfilesClient
    SOURCES PowerProfiles.cpp
    HEADERS PowerProfiles.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
