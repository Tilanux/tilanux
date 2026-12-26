find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(locale-client-tests KeyboardLayoutsTest.cpp LocaleTest.cpp)
target_link_libraries(locale-client-tests PRIVATE Tilanux::LocaleClient GTest::gtest_main)
# Each case owns org.freedesktop.locale1 on the shared session bus.
gtest_discover_tests(locale-client-tests PROPERTIES RESOURCE_LOCK locale-session-bus)
