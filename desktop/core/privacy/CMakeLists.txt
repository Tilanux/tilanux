project(titanium-privacy)
set(TARGET titanium-privacy)

set(SOURCES
    captureswitches.cpp
    captureswitches.h
    main.cpp
    privacyservice.cpp
    privacyservice.h
    usbcameras.cpp
    usbcameras.h
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    Titanium::ToolkitBase
    titanium-core-common
)

configure_file(org.titanium.Privacy.service.in org.titanium.Privacy.service @ONLY)
configure_file(titanium-privacy.service.in titanium-privacy.service @ONLY)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.titanium.Privacy.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.titanium.Privacy.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/titanium-privacy.service DESTINATION lib/systemd/system)
install(FILES org.titanium.privacy.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
install(FILES 60-titanium-privacy.rules DESTINATION lib/udev/rules.d)
