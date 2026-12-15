# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(GTest REQUIRED)
include(GoogleTest)

# UDisks2 built in code, for every test: no bus is reached.
add_library(disk-utility-fake STATIC fake/FakeUdisks.cpp)
target_include_directories(disk-utility-fake PUBLIC fake)
target_link_libraries(disk-utility-fake PUBLIC disk-utility-core)

# The model, the operations and the actions alone: no window can come in.
add_executable(disk-utility-logic-tests
    logic/Main.cpp
    logic/ActionsTest.cpp
    logic/CopyTest.cpp
    logic/DescribeTest.cpp
    logic/ErasePlanTest.cpp
    logic/IdentityTest.cpp
    logic/ImagesTest.cpp
    logic/ModelTest.cpp
    logic/OperationsTest.cpp
    logic/PartitionPlanTest.cpp
    logic/SystemTest.cpp
    logic/TransferTest.cpp
    logic/TreeTest.cpp
    logic/VolumeFormatTest.cpp
    logic/VolumesTest.cpp
)
target_link_libraries(disk-utility-logic-tests PRIVATE disk-utility-fake GTest::gtest)
gtest_discover_tests(disk-utility-logic-tests PROPERTIES LABELS logic)

add_executable(disk-utility-scenario-tests
    scenarios/Main.cpp
    scenarios/EraseTest.cpp
    scenarios/SafetyTest.cpp
    scenarios/ImagesTest.cpp
    scenarios/PartitionTest.cpp
    scenarios/WindowTest.cpp
    scenarios/SidebarTest.cpp
    scenarios/DetailTest.cpp
    scenarios/VolumeToolsTest.cpp
    scenarios/DialogEdgeTest.cpp
)
target_link_libraries(disk-utility-scenario-tests PRIVATE disk-utility-ui disk-utility-fake GTest::gtest)
# The application tests group every running copy of these binaries.
gtest_discover_tests(disk-utility-scenario-tests PROPERTIES LABELS scenario RESOURCE_LOCK disk-utility-ui)

# The insets and gaps of the window's own views, measured headless.
add_executable(disk-utility-layout-tests
    scenarios/Main.cpp
    layout/LayoutTest.cpp
    layout/ScrollTest.cpp
    layout/SidebarLayoutTest.cpp
)
target_include_directories(disk-utility-layout-tests PRIVATE scenarios)
target_link_libraries(disk-utility-layout-tests PRIVATE disk-utility-ui disk-utility-fake GTest::gtest)
gtest_discover_tests(disk-utility-layout-tests PROPERTIES LABELS layout RESOURCE_LOCK disk-utility-ui)
