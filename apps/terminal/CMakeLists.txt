cmake_minimum_required(VERSION 3.16)

project(titanium-terminal VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TitaniumToolkit REQUIRED)
find_package(PkgConfig REQUIRED)

add_subdirectory(lib)

add_executable(${PROJECT_NAME}
    src/findbar.cpp
    src/main.cpp
    src/processhelper.cpp
    src/settingsdialog.cpp
    src/terminalpage.cpp
    src/terminalsettings.cpp
    src/terminalwindow.cpp
    src/terminalwindowdialogs.cpp
    src/windows.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_link_libraries(${PROJECT_NAME} PRIVATE terminal-display)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY shell-integration DESTINATION ${CMAKE_INSTALL_DATADIR}/titanium-terminal)

titanium_add_translations(titanium-terminal SOURCES src DESKTOP_FILES titanium-terminal.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/titanium-terminal.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.titanium.terminal.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
