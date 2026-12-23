find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(installer-tests
    InstallationExecutionTest.cpp
    InstallationRequestTest.cpp
    LanguageConfigurationTest.cpp
    PartitionPlanTest.cpp
    PowerInhibitionTest.cpp
    RegionalConfigurationTest.cpp
    StorageDeviceDiscoveryTest.cpp
    WindowTest.cpp
)
target_link_libraries(installer-tests PRIVATE installer-service installer-application Tilanux::AccountsClient GTest::gtest_main)
gtest_discover_tests(installer-tests)

add_executable(installer-capture Capture.cpp)
target_link_libraries(installer-capture PRIVATE installer-application)
