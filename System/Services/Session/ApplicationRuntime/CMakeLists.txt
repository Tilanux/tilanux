project(tilanux-appruntime)
set(TARGET tilanux-appruntime)

pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)

set(SOURCES
    ApplicationScope.cpp
    ApplicationScope.h
    AppRuntime.cpp
    AppRuntime.h
    ChromiumSwitches.cpp
    ChromiumSwitches.h
    Main.cpp
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    tilanux-session-environment
    Tilanux::LaunchServices
    PkgConfig::Systemd
)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_BINDIR})
