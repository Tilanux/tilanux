project(tilanux-privacy)
set(TARGET tilanux-privacy)

set(SOURCES
    CaptureSwitches.cpp
    CaptureSwitches.h
    Main.cpp
    PrivacyService.cpp
    PrivacyService.h
    UsbCameras.cpp
    UsbCameras.h
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    Tilanux::Foundation
    tilanux-session-environment
)

configure_file(org.tilanux.Privacy.service.in org.tilanux.Privacy.service @ONLY)
configure_file(tilanux-privacy.service.in tilanux-privacy.service @ONLY)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.tilanux.Privacy.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Privacy.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-privacy.service DESTINATION lib/systemd/system)
install(FILES org.tilanux.privacy.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
install(FILES 60-tilanux-privacy.rules DESTINATION lib/udev/rules.d)
