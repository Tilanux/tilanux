find_package(GTest REQUIRED)
# The storage plan's property tests (PartitionPlanPropertyTest.cpp) use
# RapidCheck's Google Test integration from librapidcheck-dev.
find_package(rapidcheck REQUIRED)
include(GoogleTest)

add_executable(installer-tests
    InstallationExecutionTest.cpp
    InstallationRequestTest.cpp
    InstallationSafetyTest.cpp
    LanguageConfigurationTest.cpp
    PageLayoutTest.cpp
    PartitionPlanPropertyTest.cpp
    PartitionPlanTest.cpp
    PayloadVerificationTest.cpp
    PowerInhibitionTest.cpp
    StorageDeviceDiscoveryTest.cpp
    WindowTest.cpp
)
target_link_libraries(installer-tests PRIVATE installer-service installer-application GTest::gtest_main rapidcheck)
# The page layout test reads the catalogs the build makes.
target_compile_definitions(installer-tests PRIVATE INSTALLER_CATALOGS="${PROJECT_BINARY_DIR}/locale")
if(TARGET tilanux-installer-translations)
    add_dependencies(installer-tests tilanux-installer-translations)
endif()
gtest_discover_tests(installer-tests)

add_executable(installer-capture Capture.cpp)
target_link_libraries(installer-capture PRIVATE installer-application)
