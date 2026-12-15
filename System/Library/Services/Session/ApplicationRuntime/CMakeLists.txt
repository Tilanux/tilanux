project(tilanux-appruntime)
set(TARGET tilanux-appruntime)

pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)

set(SOURCES
    Applicationscope.cpp
    Applicationscope.h
    AppRuntime.cpp
    AppRuntime.h
    Chromiumswitches.cpp
    Chromiumswitches.h
    Main.cpp
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    tilanux-core-common
    Tilanux::LaunchServices
    PkgConfig::Systemd
)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_BINDIR})
