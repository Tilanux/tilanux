# The stopwatch's time alone, built from its source: no window.
clock_add_test(clock-stopwatch-logic-tests logic
    SOURCES StopwatchTest.cpp ${PROJECT_SOURCE_DIR}/src/stopwatch/Stopwatch.cpp
    LIBRARIES Tilanux::Foundation)
target_include_directories(clock-stopwatch-logic-tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
