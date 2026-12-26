# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_executable(setup-state-test SetupStateTest.cpp)
target_link_libraries(setup-state-test PRIVATE Tilanux::SetupState)
add_test(NAME SetupState.StateLifecycle COMMAND setup-state-test)
set_tests_properties(SetupState.StateLifecycle PROPERTIES TIMEOUT 10)
# is-pending answers each presence with its own exit status: 1 for an absent
# state, 3 for one whose presence cannot be established (ENOTDIR: a path
# component is a regular file). Nothing here runs as root or writes a state.
add_test(NAME SetupState.ToolReportsAnAbsentState
    COMMAND sh -c "\"$1\" is-pending --state-path /nonexistent-tilanux-test/setup-pending; test $? -eq 1"
            sh $<TARGET_FILE:tilanux-setup-state>)
add_test(NAME SetupState.ToolReportsAnUnknownState
    COMMAND sh -c "\"$1\" is-pending --state-path /proc/self/status/setup-pending; test $? -eq 3"
            sh $<TARGET_FILE:tilanux-setup-state>)
set_tests_properties(SetupState.ToolReportsAnAbsentState SetupState.ToolReportsAnUnknownState
    PROPERTIES TIMEOUT 10)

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

# The assistant's step order, its preselection of the installer's hints, its
# progress file, the step it resumes at and the rule that never creates a
# second account.
add_executable(setup-assistant-test PreselectionTest.cpp SetupProgressTest.cpp SetupWorkflowTest.cpp)
target_link_libraries(setup-assistant-test PRIVATE setup-assistant-application GTest::gtest_main)
gtest_discover_tests(setup-assistant-test)
# Completion only after every required step, and the assistant's end of the
# Setup shell's handoff channel over a real socket pair.
add_executable(setup-completion-test SetupCompletionTest.cpp)
target_link_libraries(setup-completion-test PRIVATE setup-assistant-application GTest::gtest_main)
gtest_discover_tests(setup-completion-test)

# The first account against a stand-in for org.freedesktop.Accounts. Each
# case owns that name on the shared session bus, as the accounts client's
# tests do.
add_executable(setup-first-account-test FirstAccountTest.cpp)
target_link_libraries(setup-first-account-test PRIVATE setup-assistant-application GTest::gtest_main)
gtest_discover_tests(setup-first-account-test PROPERTIES RESOURCE_LOCK accounts-session-bus)
# The wiping password buffer, alone in its program: the program replaces the
# array operator new and delete to read what a buffer frees.
add_executable(setup-password-buffer-test PasswordBufferTest.cpp ${PROJECT_SOURCE_DIR}/src/PasswordBuffer.cpp)
target_include_directories(setup-password-buffer-test PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(setup-password-buffer-test PRIVATE GTest::gtest_main)
gtest_discover_tests(setup-password-buffer-test)

# The pages laid out headless in English and in "en_XA", a catalog made here
# from the template that says every message twice: longer than a
# translation is likely to be, and shown through the pages' own gettext
# calls.
find_program(SETUP_MSGEN msgen REQUIRED)
find_program(SETUP_MSGFILTER msgfilter REQUIRED)
find_program(SETUP_MSGFMT msgfmt REQUIRED)
set(expanded_template ${PROJECT_SOURCE_DIR}/po/tilanux-setup-assistant.pot)
set(expanded_english ${CMAKE_CURRENT_BINARY_DIR}/en_XA-english.po)
set(expanded_po ${CMAKE_CURRENT_BINARY_DIR}/en_XA.po)
set(expanded_catalogs ${CMAKE_CURRENT_BINARY_DIR}/locale)
set(expanded_mo ${expanded_catalogs}/en_XA/LC_MESSAGES/tilanux-setup-assistant.mo)
add_custom_command(OUTPUT ${expanded_mo}
    COMMAND ${SETUP_MSGEN} --output-file=${expanded_english} ${expanded_template}
    COMMAND ${SETUP_MSGFILTER} --keep-header --input=${expanded_english} --output-file=${expanded_po}
            sed -e "s/.*/& &/"
    COMMAND ${CMAKE_COMMAND} -E make_directory ${expanded_catalogs}/en_XA/LC_MESSAGES
    COMMAND ${SETUP_MSGFMT} --output-file=${expanded_mo} ${expanded_po}
    DEPENDS ${expanded_template}
    VERBATIM)
add_custom_target(setup-assistant-expanded-catalog DEPENDS ${expanded_mo})
add_executable(setup-assistant-layout-test PageLayoutTest.cpp)
target_compile_definitions(setup-assistant-layout-test PRIVATE
    SETUP_TEST_CATALOGS="${expanded_catalogs}"
    OFFERED_LANGUAGES_SOURCE="${PROJECT_SOURCE_DIR}/data/offered-languages")
target_link_libraries(setup-assistant-layout-test PRIVATE setup-assistant-application GTest::gtest_main)
add_dependencies(setup-assistant-layout-test setup-assistant-expanded-catalog)
gtest_discover_tests(setup-assistant-layout-test)
