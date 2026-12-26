find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(installer-tests
    InstallationExecutionTest.cpp
    InstallationRequestTest.cpp
    LanguageConfigurationTest.cpp
    PartitionPlanTest.cpp
    PayloadVerificationTest.cpp
    PowerInhibitionTest.cpp
    StorageDeviceDiscoveryTest.cpp
    WindowTest.cpp
)
target_link_libraries(installer-tests PRIVATE installer-service installer-application GTest::gtest_main)
gtest_discover_tests(installer-tests)

# Property tests (TargetConfigurationPropertyTest.cpp) use RapidCheck's Google
# Test integration (rapidcheck/gtest.h, RC_GTEST_PROP). librapidcheck-dev ships
# the find_package config; the rapidcheck target carries the include path.
find_package(rapidcheck REQUIRED)
add_executable(installer-property-tests TargetConfigurationPropertyTest.cpp)
target_link_libraries(installer-property-tests PRIVATE installer-service GTest::gtest_main rapidcheck)
gtest_discover_tests(installer-property-tests)

add_executable(installer-capture Capture.cpp)
target_link_libraries(installer-capture PRIVATE installer-application)
