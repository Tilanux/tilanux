# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# cmake -DBINARY_DIR=<build> -DPREFIX=<scratch> -DEXPECTED=<list> -P InstalledHeaders.cmake
#
# Installs the built project into a scratch prefix and fails unless the
# headers under include/ are exactly the expected list, each a regular
# file: moving a source header must never move or drop an SDK include path.
cmake_minimum_required(VERSION 3.22)
foreach(variable BINARY_DIR PREFIX EXPECTED)
    if(NOT ${variable})
        message(FATAL_ERROR "${variable} is required")
    endif()
endforeach()
file(REMOVE_RECURSE ${PREFIX})
# The default component is every rule of the project; naming it keeps the
# build's own install_manifest.txt untouched.
execute_process(
    COMMAND ${CMAKE_COMMAND} -DCMAKE_INSTALL_PREFIX=${PREFIX} -DCMAKE_INSTALL_COMPONENT=Unspecified
        -P ${BINARY_DIR}/cmake_install.cmake
    RESULT_VARIABLE result OUTPUT_QUIET)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Installing ${BINARY_DIR} into ${PREFIX} failed: ${result}")
endif()
file(GLOB_RECURSE installed LIST_DIRECTORIES false RELATIVE ${PREFIX} ${PREFIX}/include/*)
list(SORT installed)
file(STRINGS ${EXPECTED} expected REGEX "^[^#]")
list(SORT expected)
set(problems)
foreach(header ${installed})
    if(IS_SYMLINK ${PREFIX}/${header})
        list(APPEND problems "installed as a symbolic link: ${header}")
    endif()
    if(NOT header IN_LIST expected)
        list(APPEND problems "unexpected: ${header}")
    endif()
endforeach()
foreach(header ${expected})
    if(NOT header IN_LIST installed)
        list(APPEND problems "missing: ${header}")
    endif()
endforeach()
if(problems)
    list(JOIN problems "\n  " text)
    message(FATAL_ERROR "The installed headers differ from ${EXPECTED}:\n  ${text}")
endif()
list(LENGTH installed count)
message(STATUS "${count} headers installed at their SDK paths")
