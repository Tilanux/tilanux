# The timers' arithmetic alone, built from its source: no window.
clock_add_test(clock-timers-logic-tests logic
    SOURCES TimermathTest.cpp ${PROJECT_SOURCE_DIR}/src/timers/Timermath.cpp
    LIBRARIES clock-store)
target_include_directories(clock-timers-logic-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
