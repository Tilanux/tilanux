cmake_minimum_required(VERSION 3.22)

project(titanium-dm
    VERSION 1.0
    DESCRIPTION "Titanium display manager"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
option(BUILD_TESTING "Build the test suite" OFF)
include(CTest)

find_package(TitaniumToolkit REQUIRED)
find_library(PAM_LIBRARY pam)
if(NOT PAM_LIBRARY)
    message(FATAL_ERROR "titanium-dm needs libpam")
endif()

set(DM_HELPER_PATH ${CMAKE_INSTALL_FULL_LIBEXECDIR}/titanium-dm-helper)
set(DM_SESSION_WRAPPER ${CMAKE_INSTALL_FULL_LIBEXECDIR}/titanium-dm-session)

add_library(titanium-dm-common STATIC common/wire.cpp)
target_link_libraries(titanium-dm-common PUBLIC Titanium::ToolkitBase)

add_executable(titanium-dm
    daemon/backgrounds.cpp
    daemon/config.cpp
    daemon/daemon.cpp
    daemon/greeterserver.cpp
    daemon/helperprocess.cpp
    daemon/main.cpp
    daemon/sessions.cpp
    daemon/state.cpp
    daemon/terminal.cpp
)
target_compile_definitions(titanium-dm PRIVATE
    DM_HELPER_PATH="${DM_HELPER_PATH}"
    DM_SESSION_WRAPPER="${DM_SESSION_WRAPPER}"
)
target_link_libraries(titanium-dm PRIVATE titanium-dm-common)

# No event loop and no threads: PAM modules and the session's fork run here.
add_executable(titanium-dm-helper helper/main.cpp)
target_link_libraries(titanium-dm-helper PRIVATE titanium-dm-common ${PAM_LIBRARY})

install(TARGETS titanium-dm DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS titanium-dm-helper DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(PROGRAMS data/titanium-dm-session DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES data/titanium-dm.service DESTINATION /usr/lib/systemd/system)
install(FILES data/titanium-dm.pam DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d
        RENAME titanium-dm)
install(FILES data/titanium-dm-greeter.pam DESTINATION ${CMAKE_INSTALL_FULL_SYSCONFDIR}/pam.d
        RENAME titanium-dm-greeter)
install(FILES data/org.titanium.DisplayManager.conf
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
foreach(unit pipewire.socket pipewire.service pipewire-pulse.socket pipewire-pulse.service
        wireplumber.service filter-chain.service)
    install(FILES data/no-greeter-audio.conf
            DESTINATION /usr/lib/systemd/user/${unit}.d
            RENAME titanium-dm.conf)
endforeach()

titanium_add_translations(titanium-dm SOURCES daemon helper)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
