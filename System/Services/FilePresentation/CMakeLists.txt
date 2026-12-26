# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(FilePresentation VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)
include(CMakePackageConfigHelpers)

find_package(TilanuxUI REQUIRED)
find_package(TilanuxSystem REQUIRED)
find_package(TilanuxFiles REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

# ---------------------------------------------------------------------------
# The shared library: listing, the folder model, thumbnails, file operations,
# MIME and the file-browsing views and dialogs shared by the chooser, the
# previews, the desktop surface and the Files browser. The browser links it;
# the capability logic has one owner and is never duplicated.
# ---------------------------------------------------------------------------
add_library(filepresentation SHARED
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
    src/views/Colors.cpp
    src/views/CompletionPopup.cpp
    src/views/FolderListView.cpp
    src/views/FolderMenu.cpp
    src/views/FolderView.cpp
    src/views/IconGridView.cpp
    src/views/PathBar.cpp
    src/views/PreviewClient.cpp
    src/views/RenameEditor.cpp
    src/views/Style.cpp
    src/dialogs/ArchivePasswordDialog.cpp
    src/dialogs/ArchivePasswordPrompt.cpp
    src/dialogs/Dialogs.cpp
    src/dialogs/IoTaskDialog.cpp
    src/dialogs/OpenWithDialog.cpp
    src/dialogs/ProgressRow.cpp
    src/dialogs/PropertiesDialog.cpp
    src/dialogs/UnlockDialog.cpp
    src/preview/FontPreview.cpp
)
add_library(Tilanux::FilePresentation ALIAS filepresentation)
set_target_properties(filepresentation PROPERTIES
    EXPORT_NAME FilePresentation
    OUTPUT_NAME filepresentation
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
)
target_include_directories(filepresentation PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tilanux-filepresentation>
)
target_link_libraries(filepresentation PUBLIC Tilanux::UI Tilanux::Files Tilanux::FilesThumbnails)

# ---------------------------------------------------------------------------
# The capability services: the file chooser, Quick Look and the desktop file
# surface. A static library so the resident process and its tests share them.
# ---------------------------------------------------------------------------
add_library(fp-services STATIC
    src/app/ChooserService.cpp
    src/app/PreviewService.cpp
    src/app/Service.cpp
    src/chooser/ChooserWindow.cpp
    src/chooser/FileChooser.cpp
    src/preview/PreviewController.cpp
    src/preview/PreviewWindow.cpp
    src/desktop/DesktopGridView.cpp
    src/desktop/DesktopSurface.cpp
    src/desktop/DesktopWindow.cpp
)
# Tilanux::System: the service posts notifications through its client.
target_link_libraries(fp-services PUBLIC filepresentation Tilanux::System PkgConfig::ICU)

# tilanux-file-presentation: the resident process owning the system file
# chooser (org.tilanux.FileChooser), Quick Look (org.tilanux.FilePreview) and
# the desktop file surface on the session's trusted connection. The process
# composition (Service) lives in fp-services so the component tests run it.
add_executable(tilanux-file-presentation
    src/app/Main.cpp
)
target_link_libraries(tilanux-file-presentation PRIVATE fp-services)
install(TARGETS tilanux-file-presentation RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# The capability's D-Bus activation: the chooser and the preview start on
# demand; the names stay stable while their owner moves to this package.
configure_file(data/org.tilanux.FileChooser.service.in org.tilanux.FileChooser.service @ONLY)
configure_file(data/org.tilanux.FilePreview.service.in org.tilanux.FilePreview.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileChooser.service
              ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FilePreview.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
# Mounting and unlocking internal drives is a file-presentation capability:
# the chooser and the desktop surface need it when the browser is absent.
install(FILES data/60-tilanux-file-presentation.rules
        DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d)

# Install and export the shared library so the Files browser links it.
install(TARGETS filepresentation EXPORT FilePresentationTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY src/core src/model src/ops src/views src/dialogs
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-filepresentation
    FILES_MATCHING PATTERN "*.h")
install(FILES src/preview/FontPreview.h
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tilanux-filepresentation/preview)
install(EXPORT FilePresentationTargets
    NAMESPACE Tilanux::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxFilePresentation)
configure_package_config_file(TilanuxFilePresentationConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxFilePresentationConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxFilePresentation)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/TilanuxFilePresentationConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxFilePresentationConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/TilanuxFilePresentationConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/TilanuxFilePresentation)

tilanux_add_translations(tilanux-file-presentation SOURCES src)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
