# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

include(GoogleTest)

# The model alone: no toolkit, so no window can come in.
add_executable(calendar-logic-tests
    logic/Main.cpp
    logic/CoreTest.cpp
    logic/RemindersTest.cpp
    ${PROJECT_SOURCE_DIR}/src/ReminderService.cpp
)
target_link_libraries(calendar-logic-tests PRIVATE calendar-core GTest::gtest)
gtest_discover_tests(calendar-logic-tests PROPERTIES LABELS logic)

add_executable(calendar-scenario-tests
    scenarios/Main.cpp
    scenarios/CalendarsTest.cpp
    scenarios/EditorTest.cpp
    scenarios/EventsTest.cpp
    scenarios/ViewsTest.cpp
)
target_link_libraries(calendar-scenario-tests PRIVATE calendar-ui GTest::gtest)
gtest_discover_tests(calendar-scenario-tests PROPERTIES LABELS scenario)

add_executable(calendar-layout-tests layout/LayoutTest.cpp)
target_link_libraries(calendar-layout-tests PRIVATE calendar-ui GTest::gtest)
gtest_discover_tests(calendar-layout-tests PROPERTIES LABELS layout)

add_executable(calendar-capture layout/Capture.cpp)
target_link_libraries(calendar-capture PRIVATE calendar-ui)
