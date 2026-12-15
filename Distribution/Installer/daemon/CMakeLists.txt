add_library(installer-service STATIC
    disks.cpp
    disks.h
    installerservice.cpp
    installerservice.h
    installjob.cpp
    installjob.h
    keepawake.cpp
    keepawake.h
    layout.cpp
    layout.h
    plan.cpp
    plan.h
)
target_include_directories(installer-service PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(installer-service PUBLIC installer-common)

add_executable(tilanux-installer-service main.cpp)
target_link_libraries(tilanux-installer-service PRIVATE installer-service)

configure_file(org.tilanux.Installer.service.in org.tilanux.Installer.service @ONLY)
configure_file(tilanux-installer.service.in tilanux-installer.service @ONLY)

install(TARGETS tilanux-installer-service DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.tilanux.Installer.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Installer.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-installer.service DESTINATION lib/systemd/system)
install(FILES org.tilanux.installer.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
