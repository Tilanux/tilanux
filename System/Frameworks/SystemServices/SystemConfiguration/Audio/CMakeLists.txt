find_package(PkgConfig REQUIRED)
pkg_check_modules(PIPEWIRE REQUIRED libpipewire-0.3>=0.3.65)
pkg_check_modules(SPA REQUIRED libspa-0.2)

tilanux_add_client(audio TARGET AudioClient
    SOURCES
        AudioModel.cpp
        AudioObject.cpp
        Backend.cpp
        VolumeMonitor.cpp
    HEADERS
        AudioModel.h
        AudioObject.h
        Backend.h
        VolumeMonitor.h
)
# By path and name rather than as imported targets, which the installed package would have to recreate.
target_include_directories(tilanux-audio-client PUBLIC ${PIPEWIRE_INCLUDE_DIRS} ${SPA_INCLUDE_DIRS})
target_link_libraries(tilanux-audio-client PUBLIC ${PIPEWIRE_LIBRARIES})

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
