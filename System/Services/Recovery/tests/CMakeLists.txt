# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(recovery-tests
    AptHookPayloadTest.cpp
    BootEntryCheckTest.cpp
    BootloaderReinstallationTest.cpp
    DpkgStatusTest.cpp
    GrubMenuTest.cpp
    RecoveryConfigurationTest.cpp
    RecoveryStatusTest.cpp
    RestorationTest.cpp
    RootFreeSpaceTest.cpp
    SnapshotMenuTest.cpp
    SnapshotPolicyTest.cpp
    SystemLayoutTest.cpp
    TimeshiftTest.cpp
    TransactionHookTest.cpp
    TransactionTargetTest.cpp
    UnprotectedOverrideTest.cpp
)
target_link_libraries(recovery-tests PRIVATE recovery-protection GTest::gtest_main)
gtest_discover_tests(recovery-tests)
