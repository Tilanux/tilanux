find_package(TilanuxUI REQUIRED)

add_executable(tilanux-polkit-agent
    Main.cpp
    PolKitAgentListener.cpp
    PolKitAgentListener.h
    AuthSession.cpp
    AuthSession.h
    Dialog.cpp
    Dialog.h
)
set_target_properties(tilanux-polkit-agent PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)

target_link_libraries(tilanux-polkit-agent PRIVATE Tilanux::UI)

install(TARGETS tilanux-polkit-agent
    DESTINATION ${CMAKE_INSTALL_BINDIR}
    COMPONENT Runtime
)

if(BUILD_TESTING)
    add_executable(authorization-dialog-test-client tests/DialogClient.cpp Dialog.cpp)
    target_link_libraries(authorization-dialog-test-client PRIVATE Tilanux::UI)
endif()
