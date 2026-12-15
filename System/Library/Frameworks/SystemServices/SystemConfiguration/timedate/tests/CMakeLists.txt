find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(timedate-client-tests TimeDateTest.cpp)
target_link_libraries(timedate-client-tests PRIVATE Tilanux::TimeDateClient GTest::gtest_main)
# Each case owns org.freedesktop.timedate1 on the shared session bus.
gtest_discover_tests(timedate-client-tests PROPERTIES RESOURCE_LOCK timedate-session-bus)
