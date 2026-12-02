project(titanium-applications-folder)
set(TARGET titanium-applications-folder)

set(SOURCES
    applicationsfolderservice.cpp
    applicationsfolderservice.h
    main.cpp
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    Titanium::ToolkitBase
    titanium-core-common
)

configure_file(org.titanium.ApplicationsFolder.service.in org.titanium.ApplicationsFolder.service @ONLY)
configure_file(titanium-applications-folder.service.in titanium-applications-folder.service @ONLY)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.titanium.ApplicationsFolder.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.titanium.ApplicationsFolder.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/titanium-applications-folder.service DESTINATION lib/systemd/system)
install(FILES org.titanium.applications-folder.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
