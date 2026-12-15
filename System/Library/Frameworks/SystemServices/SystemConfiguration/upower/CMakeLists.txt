tilanux_add_client(upower TARGET UPowerClient
    SOURCES BatteryStatus.cpp Device.cpp
    HEADERS BatteryStatus.h Device.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
