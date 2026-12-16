# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-settings
    VERSION 1.1
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxSystem REQUIRED)

# Where the pictures are looked up; a scratch build that is never installed
# can point it at src/ instead.
set(SETTINGS_DATA_DIR ${CMAKE_INSTALL_FULL_DATADIR}/tilanux-settings CACHE PATH "Settings' installed data")

# Each page lives in src/pages/<page>/ and registers itself, so pages are
# added without touching this file. A build may take some of them only.
set(SETTINGS_PAGES "all" CACHE STRING "The src/pages directories to build: all, or a list of their names")
file(GLOB page_directories LIST_DIRECTORIES true ${PROJECT_SOURCE_DIR}/src/pages/*)
set(SETTINGS_BUILT_PAGES)
set(SETTINGS_PAGE_SOURCES)
foreach(directory ${page_directories})
    get_filename_component(page ${directory} NAME)
    if(IS_DIRECTORY ${directory} AND (SETTINGS_PAGES STREQUAL "all" OR page IN_LIST SETTINGS_PAGES))
        list(APPEND SETTINGS_BUILT_PAGES ${page})
        file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${directory}/*.cpp)
        list(APPEND SETTINGS_PAGE_SOURCES ${sources})
    endif()
endforeach()

# The pages' models, which include nothing of the toolkit's ui: the logic
# tests build on them without a window.
set(SETTINGS_CORE_PAGE_SOURCES
    about/DeviceName.cpp
    accounts/AccountOrder.cpp
    accounts/Password.cpp
    accounts/PasswordChanger.cpp
    battery/Battery.cpp
    battery/BatteryHistory.cpp
    battery/TimeFormat.cpp
    datetime/Time.cpp
    datetime/TimeZoneMap.cpp
    defaultapps/DefaultApplications.cpp
    display/Brightness.cpp
    dock/DockSettings.cpp
    fingerprint/Fingers.cpp
    fonts/FontList.cpp
    hotcorners/HotCorners.cpp
    icontheme/IconThemes.cpp
    input/CompositorService.cpp
    keyboard/InputMethod.cpp
    keyboard/Keyboard.cpp
    language/Language.cpp
    language/Region.cpp
    menubar/MenuBarSettings.cpp
    mouse/Mouse.cpp
    network/common/NetworkList.cpp
    network/common/TextChecks.cpp
    network/proxy/ProxySettings.cpp
    network/vpn/VpnFormModel.cpp
    notifications/Notifications.cpp
    power/PowerSettings.cpp
    privacy/ComputerControl.cpp
    shortcuts/ShortcutsModel.cpp
    softwareupdate/SoftwareUpdate.cpp
    touchpad/Touchpad.cpp
    wallpaper/Wallpapers.cpp
)
set(SETTINGS_CORE_SOURCES src/window/Options.cpp)
foreach(source ${SETTINGS_CORE_PAGE_SOURCES})
    string(REGEX REPLACE "/.*" "" page ${source})
    if(page IN_LIST SETTINGS_BUILT_PAGES)
        list(APPEND SETTINGS_CORE_SOURCES src/pages/${source})
        list(REMOVE_ITEM SETTINGS_PAGE_SOURCES ${PROJECT_SOURCE_DIR}/src/pages/${source})
    endif()
endforeach()
add_library(settings-core STATIC ${SETTINGS_CORE_SOURCES})
target_include_directories(settings-core PUBLIC src)
target_link_libraries(settings-core PUBLIC Tilanux::System Tilanux::LaunchServices)

# Objects rather than an archive: a page is only referenced by its static
# registration, which a linker would drop from an archive.
add_library(settings-ui OBJECT
    src/widgets/Card.cpp
    src/widgets/Colors.cpp
    src/widgets/EmptyListOverlay.cpp
    src/widgets/FormDialog.cpp
    src/widgets/IconButton.cpp
    src/widgets/ImageSelectionItem.cpp
    src/widgets/ListRow.cpp
    src/widgets/Metrics.cpp
    src/widgets/Picture.cpp
    src/widgets/RowIcon.cpp
    src/widgets/Sections.cpp
    src/widgets/SliderRow.cpp
    src/widgets/TileGrid.cpp
    src/window/Page.cpp
    src/window/PageList.cpp
    src/window/SettingsWindow.cpp
    src/window/Sidebar.cpp
    ${SETTINGS_PAGE_SOURCES}
)
target_include_directories(settings-ui PUBLIC src)
target_compile_definitions(settings-ui PUBLIC SETTINGS_DATA_DIR="${SETTINGS_DATA_DIR}")
target_link_libraries(settings-ui PUBLIC settings-core Tilanux::UI)

# A page's own dependencies: src/pages/<page>/page.cmake finds and links
# them to settings-core, whose models need them, and through it to settings-ui.
foreach(page ${SETTINGS_BUILT_PAGES})
    if(EXISTS ${PROJECT_SOURCE_DIR}/src/pages/${page}/page.cmake)
        include(${PROJECT_SOURCE_DIR}/src/pages/${page}/page.cmake)
    endif()
endforeach()

add_executable(${PROJECT_NAME} src/Main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE settings-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY src/images/ DESTINATION ${SETTINGS_DATA_DIR}/images)

tilanux_add_translations(tilanux-settings SOURCES src DESKTOP_FILES tilanux-settings.desktop)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/tilanux-settings.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES
    org.tilanux.settings.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)

install(FILES
    src/datetime/60-tilanux-datetime.rules
    src/about/60-tilanux-device-name.rules
    DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if("startupdisk" IN_LIST SETTINGS_BUILT_PAGES)
    add_executable(tilanux-startup-disk src/startupdisk/Service.cpp)
    target_link_libraries(tilanux-startup-disk PRIVATE Tilanux::Foundation)
    install(TARGETS tilanux-startup-disk DESTINATION libexec)
    install(FILES src/startupdisk/org.tilanux.StartupDisk.service DESTINATION share/dbus-1/system-services)
    install(FILES src/startupdisk/org.tilanux.StartupDisk.conf DESTINATION share/dbus-1/system.d)
    install(FILES src/startupdisk/org.tilanux.startupdisk.policy DESTINATION share/polkit-1/actions)
    install(FILES src/startupdisk/tilanux-startup-disk.service DESTINATION lib/systemd/system)
endif()
