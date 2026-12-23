tilanux_add_client(fprint TARGET FprintClient
    SOURCES DeviceSession.cpp FingerprintEnrollment.cpp FingerprintFinger.cpp FingerprintReader.cpp
    HEADERS FingerprintEnrollment.h FingerprintFinger.h FingerprintReader.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
