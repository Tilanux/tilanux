tilanux_add_client(bluez TARGET BluezClient
    SOURCES
        BluetoothObject.cpp
        DevicesModel.cpp
        Manager.cpp
    HEADERS
        BluetoothObject.h
        DevicesModel.h
        Manager.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
