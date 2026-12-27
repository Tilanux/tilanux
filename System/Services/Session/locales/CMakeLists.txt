project(tilanux-locales)
set(TARGET tilanux-locales)

set(SOURCES
    LocalesService.cpp
    LocalesService.h
    Main.cpp
)

# The xkb layout catalog the system keyboard is checked against.
find_package(TilanuxClients REQUIRED COMPONENTS locale)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET}
    Tilanux::Foundation
    Tilanux::LocaleClient
    tilanux-session-environment
)

configure_file(org.tilanux.Locales.service.in org.tilanux.Locales.service @ONLY)
configure_file(tilanux-locales.service.in tilanux-locales.service @ONLY)

install(TARGETS ${TARGET} DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.tilanux.Locales.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Locales.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-locales.service DESTINATION lib/systemd/system)
install(FILES org.tilanux.locales.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
