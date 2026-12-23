# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(tilanux-disk-utility VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)

add_library(disk-utility-core STATIC
    src/Actions.cpp
    src/Application.cpp
    src/execution/Guard.cpp
    src/execution/Operations.cpp
    src/execution/PlanRunner.cpp
    src/images/BlankImage.cpp
    src/images/Copy.cpp
    src/images/Formats.cpp
    src/images/ImageFile.cpp
    src/images/Progress.cpp
    src/images/Size.cpp
    src/images/Transfer.cpp
    src/planning/ErasePlan.cpp
    src/planning/PartitionPlan.cpp
    src/planning/VolumeFormat.cpp
    src/udisks/Bus.cpp
    src/udisks/Describe.cpp
    src/udisks/Errors.cpp
    src/udisks/Holders.cpp
    src/udisks/Identity.cpp
    src/udisks/Model.cpp
    src/udisks/Parse.cpp
    src/udisks/Properties.cpp
    src/udisks/Smart.cpp
    src/udisks/System.cpp
    src/udisks/Tree.cpp
)
target_include_directories(disk-utility-core PUBLIC src)
target_link_libraries(disk-utility-core PUBLIC Tilanux::Foundation)

# The glyphs, built in.
file(GLOB DISK_UTILITY_ICONS CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/icons/*.svg)
set(DISK_UTILITY_EMBEDDED ${CMAKE_CURRENT_BINARY_DIR}/icons.cpp)
# A list would be split into separate arguments on the way to the script.
string(REPLACE ";" "|" DISK_UTILITY_ICON_LIST "${DISK_UTILITY_ICONS}")
add_custom_command(OUTPUT ${DISK_UTILITY_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUTPUT=${DISK_UTILITY_EMBEDDED}
            -DFILES=${DISK_UTILITY_ICON_LIST} -P ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    DEPENDS ${DISK_UTILITY_ICONS} ${PROJECT_SOURCE_DIR}/cmake/EmbedIcons.cmake
    VERBATIM)

add_library(disk-utility-ui STATIC
    src/dialogs/Cards.cpp
    src/dialogs/ChoiceButton.cpp
    src/dialogs/Erase.cpp
    src/dialogs/FirstAid.cpp
    src/dialogs/IdentityGuard.cpp
    src/dialogs/Info.cpp
    src/dialogs/Mount.cpp
    src/dialogs/Partition.cpp
    src/dialogs/PieChart.cpp
    src/dialogs/Rename.cpp
    src/dialogs/Smart.cpp
    src/dialogs/Unlock.cpp
    src/dialogs/VolumeActions.cpp
    src/dialogs/VolumeTools.cpp
    src/dialogs/CopyProgress.cpp
    src/dialogs/DiskImages.cpp
    src/dialogs/NewImage.cpp
    src/dialogs/Restore.cpp
    src/views/Context.cpp
    src/views/Detail.cpp
    src/views/DetailCards.cpp
    src/views/DetailContent.cpp
    src/views/DiskWindow.cpp
    src/views/Sidebar.cpp
    src/views/Style.cpp
    src/views/Toolbar.cpp
    ${DISK_UTILITY_EMBEDDED}
)
target_include_directories(disk-utility-ui PUBLIC src)
target_link_libraries(disk-utility-ui PUBLIC disk-utility-core Tilanux::UI)

add_executable(${PROJECT_NAME} src/Main.cpp)
target_compile_definitions(${PROJECT_NAME} PRIVATE DISK_UTILITY_VERSION="${PROJECT_VERSION}")
target_link_libraries(${PROJECT_NAME} PRIVATE disk-utility-ui)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

tilanux_add_translations(tilanux-disk-utility SOURCES src DESKTOP_FILES tilanux-disk-utility.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-disk-utility.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES org.tilanux.disk-utility.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
