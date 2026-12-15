find_package(GTest REQUIRED)
include(GoogleTest)

# The emulator and the session alone: no toolkit view library, so no window can come in.
add_executable(terminal-logic-tests
    logic/Main.cpp
    logic/LinksTest.cpp
    logic/ProxyTest.cpp
    logic/SessionTest.cpp
    logic/ShellIntegrationTest.cpp
    logic/TerminalTest.cpp
)
target_link_libraries(terminal-logic-tests PRIVATE terminal-emulator GTest::gtest)
target_compile_definitions(terminal-logic-tests PRIVATE TERMINAL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
gtest_discover_tests(terminal-logic-tests PROPERTIES LABELS logic)

# The windows and tabs on the headless platform.
set(TERMINAL_WINDOW_SOURCES
    ../src/FindBar.cpp
    ../src/ProcessHelper.cpp
    ../src/SettingsDialog.cpp
    ../src/TerminalPage.cpp
    ../src/TerminalSettings.cpp
    ../src/TerminalWindow.cpp
    ../src/TerminalWindowDialogs.cpp
    ../src/Windows.cpp
)

add_executable(terminal-scenario-tests
    scenarios/Main.cpp
    scenarios/InputTest.cpp
    scenarios/InteractionTest.cpp
    scenarios/MenuTest.cpp
    scenarios/TabsTest.cpp
    scenarios/ViewTest.cpp
    ${TERMINAL_WINDOW_SOURCES}
)
target_include_directories(terminal-scenario-tests PRIVATE ../src)
target_compile_definitions(terminal-scenario-tests PRIVATE TERMINAL_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_link_libraries(terminal-scenario-tests PRIVATE terminal-display GTest::gtest)
gtest_discover_tests(terminal-scenario-tests PROPERTIES LABELS scenario)

add_executable(terminal-layout-tests
    layout/DisplayTest.cpp
    layout/LayoutTest.cpp
    layout/ScrollingTest.cpp
    ${TERMINAL_WINDOW_SOURCES}
)
target_include_directories(terminal-layout-tests PRIVATE ../src)
target_link_libraries(terminal-layout-tests PRIVATE terminal-display GTest::gtest)
gtest_discover_tests(terminal-layout-tests PROPERTIES LABELS layout)

# Throughput, measured as in the terminal's performance notes.
add_executable(termbench TermBench.cpp)
target_link_libraries(termbench PRIVATE terminal-emulator)
