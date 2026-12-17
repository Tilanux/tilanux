# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-terminal VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(PkgConfig REQUIRED)

add_subdirectory(../../Library/Frameworks/Terminal terminal-display)

add_executable(${PROJECT_NAME}
    src/FindBar.cpp
    src/Main.cpp
    src/ProcessHelper.cpp
    src/SettingsDialog.cpp
    src/TerminalPage.cpp
    src/TerminalSettings.cpp
    src/TerminalWindow.cpp
    src/TerminalWindowDialogs.cpp
    src/Windows.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_link_libraries(${PROJECT_NAME} PRIVATE terminal-display)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY shell-integration DESTINATION ${CMAKE_INSTALL_DATADIR}/tilanux-terminal)

tilanux_add_translations(tilanux-terminal SOURCES src DESKTOP_FILES tilanux-terminal.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-terminal.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.terminal.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
