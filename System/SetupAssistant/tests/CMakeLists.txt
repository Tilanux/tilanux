# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_executable(setup-state-test SetupStateTest.cpp)
target_link_libraries(setup-state-test PRIVATE Tilanux::SetupState)
add_test(NAME SetupState.StateLifecycle COMMAND setup-state-test)
set_tests_properties(SetupState.StateLifecycle PROPERTIES TIMEOUT 10)
