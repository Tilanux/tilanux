# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-calculator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)

add_library(calculator-engine STATIC
    src/Calculator.cpp
    src/Decimal.cpp
    src/Evaluator.cpp
)
target_include_directories(calculator-engine PUBLIC src)

# The glyphs, built in.
file(GLOB CALCULATOR_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(CALCULATOR_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" CALCULATOR_ICON_LIST "${CALCULATOR_ICONS}")
add_custom_command(OUTPUT ${CALCULATOR_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${CALCULATOR_EMBEDDED}
            -DFILES=${CALCULATOR_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${CALCULATOR_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(calculator-ui STATIC
    src/ui/CalculatorWindow.cpp
    src/ui/Colors.cpp
    src/ui/ExpressionField.cpp
    src/ui/HistoryView.cpp
    src/ui/Keypad.cpp
    ${CALCULATOR_EMBEDDED}
)
target_include_directories(calculator-ui PUBLIC src src/ui)
target_link_libraries(calculator-ui PUBLIC calculator-engine Tilanux::UI)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE CALCULATOR_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE calculator-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-calculator SOURCES src DESKTOP_FILES tilanux-calculator.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-calculator.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.calculator.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
