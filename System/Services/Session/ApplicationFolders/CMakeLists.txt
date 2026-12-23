project(tilanux-applications-folder)
set(TARGET tilanux-applications-folder)

set(SOURCES
    ApplicationsFolderService.cpp
    ApplicationsFolderService.h
    Main.cpp
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    Tilanux::Foundation
    tilanux-session-environment
)

configure_file(org.tilanux.ApplicationsFolder.service.in org.tilanux.ApplicationsFolder.service @ONLY)
configure_file(tilanux-applications-folder.service.in tilanux-applications-folder.service @ONLY)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.tilanux.ApplicationsFolder.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.ApplicationsFolder.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-applications-folder.service DESTINATION lib/systemd/system)
install(FILES org.tilanux.applications-folder.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
