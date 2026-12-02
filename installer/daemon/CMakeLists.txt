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

add_executable(titanium-installer-service main.cpp)
target_link_libraries(titanium-installer-service PRIVATE installer-service)

configure_file(org.titanium.Installer.service.in org.titanium.Installer.service @ONLY)
configure_file(titanium-installer.service.in titanium-installer.service @ONLY)

install(TARGETS titanium-installer-service DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.titanium.Installer.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.titanium.Installer.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/titanium-installer.service DESTINATION lib/systemd/system)
install(FILES org.titanium.installer.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
