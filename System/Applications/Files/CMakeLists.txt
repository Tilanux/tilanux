# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(filemanager LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxSystem REQUIRED)
find_package(TilanuxFiles REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

# ---------------------------------------------------------------------------
# The file manager's models: listing, sorting, selection, file operations
# through the daemon. No UI beyond the clipboard.
# ---------------------------------------------------------------------------
add_library(fm-core STATIC
    src/core/Config.cpp
    src/core/Dates.cpp
    src/core/DSStore.cpp
    src/core/FileItem.cpp
    src/core/Launcher.cpp
    src/core/Lister.cpp
    src/core/Preferences.cpp
    src/core/PreviewKeys.cpp
    src/core/StandardFolders.cpp
    src/core/Mounts.cpp
    src/core/Thumbnails.cpp
    src/model/FolderContents.cpp
    src/model/FolderModel.cpp
    src/model/FolderSizeCache.cpp
    src/model/PathBarModel.cpp
    src/model/PathHistory.cpp
    src/model/Places.cpp
    src/model/Positioner.cpp
    src/ops/Operations.cpp
)
target_include_directories(fm-core PUBLIC src)
target_link_libraries(fm-core PUBLIC Tilanux::UI Tilanux::Files Tilanux::FilesThumbnails)

# The browser window, its views and dialogs.
add_library(fm-ui STATIC
    src/views/Colors.cpp
    src/views/CompletionPopup.cpp
    src/views/FolderMenu.cpp
    src/views/FolderPage.cpp
    src/views/FolderView.cpp
    src/views/FolderWindow.cpp
    src/views/FolderGridView.cpp
    src/views/IconGridView.cpp
    src/views/FolderListView.cpp
    src/views/PathBar.cpp
    src/views/PreviewClient.cpp
    src/views/RenameEditor.cpp
    src/views/Sidebar.cpp
    src/views/Style.cpp
    src/dialogs/ArchivePasswordDialog.cpp
    src/dialogs/ArchivePasswordPrompt.cpp
    src/dialogs/IoTaskDialog.cpp
    src/dialogs/OpenWithDialog.cpp
    src/dialogs/ProgressRow.cpp
    src/dialogs/PropertiesDialog.cpp
    src/dialogs/ServerDialogs.cpp
    src/dialogs/UnlockDialog.cpp
    src/chooser/ChooserWindow.cpp
    src/desktop/DesktopGridView.cpp
    src/desktop/DesktopSurface.cpp
    src/desktop/DesktopWindow.cpp
    src/chooser/FileChooser.cpp
    src/preview/FontPreview.cpp
    src/preview/PreviewController.cpp
    src/preview/PreviewWindow.cpp
)
target_link_libraries(fm-ui PUBLIC fm-core PkgConfig::ICU)

add_executable(tilanux-filemanager
    src/app/Application.cpp
    src/app/ChooserService.cpp
    src/app/Dialogs.cpp
    src/app/Main.cpp
    src/app/PreviewService.cpp
)
target_link_libraries(tilanux-filemanager PRIVATE fm-ui Tilanux::System)
install(TARGETS tilanux-filemanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
configure_file(data/org.tilanux.FileManager1.service.in org.tilanux.FileManager1.service @ONLY)
configure_file(data/org.tilanux.FilePreview.service.in org.tilanux.FilePreview.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileManager1.service
              ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FilePreview.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
install(FILES data/60-tilanux-filemanager.rules DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d)

tilanux_add_translations(tilanux-filemanager SOURCES src
                          DESKTOP_FILES data/tilanux-filemanager.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-filemanager.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES data/org.tilanux.files.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
