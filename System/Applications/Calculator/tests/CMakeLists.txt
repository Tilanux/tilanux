# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(GTest REQUIRED)
include(GoogleTest)

# The model alone: no toolkit, so no window can come in.
add_executable(calculator-logic-tests
    logic/Main.cpp
    logic/CalculatorTest.cpp
    logic/DecimalTest.cpp
    logic/EvaluatorTest.cpp
)
target_link_libraries(calculator-logic-tests PRIVATE calculator-engine GTest::gtest)
gtest_discover_tests(calculator-logic-tests PROPERTIES LABELS logic)

add_executable(calculator-scenario-tests
    scenarios/Main.cpp
    scenarios/KeyboardTest.cpp
    scenarios/KeypadTest.cpp
    scenarios/MenuTest.cpp
)
target_link_libraries(calculator-scenario-tests PRIVATE calculator-ui GTest::gtest)
# The application tests group every running copy of these binaries.
gtest_discover_tests(calculator-scenario-tests PROPERTIES LABELS scenario RESOURCE_LOCK calculator-ui)

add_executable(calculator-layout-tests layout/LayoutTest.cpp)
target_link_libraries(calculator-layout-tests PRIVATE calculator-ui GTest::gtest)
gtest_discover_tests(calculator-layout-tests PROPERTIES LABELS layout RESOURCE_LOCK calculator-ui)

add_executable(calculator-capture layout/Capture.cpp)
target_link_libraries(calculator-capture PRIVATE calculator-ui)
