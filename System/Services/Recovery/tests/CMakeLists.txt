# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
find_package(GTest REQUIRED)
include(GoogleTest)
# Property tests (SnapshotPolicyPropertyTest.cpp) use RapidCheck's Google
# Test integration (rapidcheck/gtest.h, RC_GTEST_PROP); librapidcheck-dev
# ships the find_package config and the gtest header.
find_package(rapidcheck REQUIRED)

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
    SnapshotPolicyPropertyTest.cpp
    SnapshotPolicyTest.cpp
    SystemLayoutTest.cpp
    TimeshiftTest.cpp
    TransactionHookTest.cpp
    TransactionProtectionTest.cpp
    TransactionTargetTest.cpp
    UnprotectedOverrideTest.cpp
)
target_link_libraries(recovery-tests PRIVATE recovery-protection GTest::gtest_main rapidcheck)
gtest_discover_tests(recovery-tests)
