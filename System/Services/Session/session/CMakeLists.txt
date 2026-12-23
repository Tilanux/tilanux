project(tilanux-session)
set(TARGET tilanux-session)

pkg_check_modules(Systemd REQUIRED IMPORTED_TARGET libsystemd)

set(SOURCES
    Application.cpp
    AutostartEntries.cpp
    JournalStream.cpp
    Main.cpp
    ProcessManager.cpp
    RestartPolicy.cpp
    CompositorProcess.cpp
    XwaylandEnvironment.cpp
    ShellProcess.cpp
    ShellConnection.cpp
    Power.cpp
    UserDirectories.cpp
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
        tilanux-session-environment
        Tilanux::LaunchServices
        PkgConfig::Systemd
)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS tilanux-wayland-session DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES document-portal-stop.conf
        DESTINATION /usr/lib/systemd/user/xdg-document-portal.service.d
        RENAME tilanux-session.conf)
install(FILES tilanux-mimeapps.list DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
