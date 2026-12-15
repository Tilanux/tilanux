# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(text-editor-core-tests
    TestMain.cpp
    CoreTest.cpp
)
target_link_libraries(text-editor-core-tests PRIVATE editor-core GTest::gtest)
gtest_discover_tests(text-editor-core-tests)

add_executable(text-editor-ui-tests
    TestMain.cpp
    ViewTest.cpp
    AppTest.cpp
)
target_compile_definitions(text-editor-ui-tests PRIVATE TEXT_EDITOR_UI_TESTS)
target_link_libraries(text-editor-ui-tests PRIVATE editor-ui GTest::gtest)
gtest_discover_tests(text-editor-ui-tests)

add_executable(text-editor-capture Capture.cpp)
target_link_libraries(text-editor-capture PRIVATE editor-ui)

# The editor on the live session with a scratch settings file: text-editor-live SCRATCH [FILE...].
add_executable(text-editor-live ${PROJECT_SOURCE_DIR}/src/Main.cpp)
target_compile_definitions(text-editor-live PRIVATE TEXT_EDITOR_LIVE_TEST)
target_link_libraries(text-editor-live PRIVATE editor-ui)
