# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_executable(setup-state-test SetupStateTest.cpp)
target_link_libraries(setup-state-test PRIVATE Tilanux::SetupState)
add_test(NAME SetupState.StateLifecycle COMMAND setup-state-test)
set_tests_properties(SetupState.StateLifecycle PROPERTIES TIMEOUT 10)

# The offered-language catalog: unit tests and the Property 6 RapidCheck
# test, against the catalog in the source tree and the SUPPORTED list of the
# Debian release the build runs on (the locales package; see the packaging's
# test-dependencies).
find_package(GTest REQUIRED)
find_package(rapidcheck REQUIRED)
include(GoogleTest)
add_executable(offered-languages-test OfferedLanguagesTest.cpp OfferedLanguagesPropertyTest.cpp)
target_compile_definitions(offered-languages-test PRIVATE
    OFFERED_LANGUAGES_SOURCE="${PROJECT_SOURCE_DIR}/data/offered-languages")
target_link_libraries(offered-languages-test PRIVATE tilanux-offered-languages GTest::gtest_main rapidcheck)
gtest_discover_tests(offered-languages-test)

# The assistant's step order and its preselection of the installer's hints.
add_executable(setup-assistant-test PreselectionTest.cpp SetupWorkflowTest.cpp)
target_link_libraries(setup-assistant-test PRIVATE setup-assistant-application GTest::gtest_main)
gtest_discover_tests(setup-assistant-test)
