find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(installer-tests
    DisksTest.cpp
    InstallerTest.cpp
    KeepAwakeTest.cpp
    LanguagesTest.cpp
    PartitioningTest.cpp
    PlanTest.cpp
    TimeZonesTest.cpp
    WindowTest.cpp
)
target_link_libraries(installer-tests PRIVATE installer-service installer-ui Tilanux::AccountsClient GTest::gtest_main)
gtest_discover_tests(installer-tests)

add_executable(installer-capture Capture.cpp)
target_link_libraries(installer-capture PRIVATE installer-ui)
