find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(hostname-client-tests HostnameTest.cpp)
target_link_libraries(hostname-client-tests PRIVATE Tilanux::HostnameClient GTest::gtest_main)
# Each case owns org.freedesktop.hostname1 on the shared session bus.
gtest_discover_tests(hostname-client-tests PROPERTIES RESOURCE_LOCK hostname-session-bus)
