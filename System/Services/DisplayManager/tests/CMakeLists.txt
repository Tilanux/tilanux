find_package(GTest REQUIRED)

add_executable(dm-test
    DmTest.cpp
    TerminalStub.cpp
    ../daemon/Backgrounds.cpp
    ../daemon/Config.cpp
    ../daemon/Daemon.cpp
    ../daemon/GreeterServer.cpp
    ../daemon/HelperProcess.cpp
    ../daemon/Sessions.cpp
    ../daemon/State.cpp
    ../daemon/UsableAccounts.cpp
)
target_compile_definitions(dm-test PRIVATE
    DM_HELPER_PATH="/nonexistent/tilanux-dm-helper"
    DM_SESSION_WRAPPER="/nonexistent/tilanux-dm-session"
    # The PAM service files the package installs, read as they are shipped.
    DM_TEST_DATA_DIR="${PROJECT_SOURCE_DIR}/data"
)
target_include_directories(dm-test PRIVATE ${PROJECT_SOURCE_DIR})
target_link_libraries(dm-test PRIVATE tilanux-dm-ipc Tilanux::SetupState GTest::gtest)
add_test(NAME dm COMMAND dm-test)
