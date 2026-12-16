# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(installer-tests
    InstallerTest.cpp
    LanguagesTest.cpp
    TimeZonesTest.cpp
)
target_link_libraries(installer-tests PRIVATE installer-ui GTest::gtest_main)
gtest_discover_tests(installer-tests)
