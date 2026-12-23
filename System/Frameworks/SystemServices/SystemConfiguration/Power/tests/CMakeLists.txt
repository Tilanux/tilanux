find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(upower-client-tests UpowerTest.cpp)
target_link_libraries(upower-client-tests PRIVATE Tilanux::UPowerClient GTest::gtest_main)
# Each case owns org.freedesktop.UPower on the shared session bus.
gtest_discover_tests(upower-client-tests PROPERTIES RESOURCE_LOCK upower-session-bus TIMEOUT 60)
add_executable(powerprofiles-client-tests PowerProfilesTest.cpp)
target_link_libraries(powerprofiles-client-tests PRIVATE Tilanux::PowerProfilesClient GTest::gtest_main)
# Each case owns org.freedesktop.UPower.PowerProfiles on the shared session bus.
gtest_discover_tests(powerprofiles-client-tests PROPERTIES RESOURCE_LOCK powerprofiles-session-bus)
