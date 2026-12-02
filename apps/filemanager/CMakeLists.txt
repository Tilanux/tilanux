# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)

project(filemanager LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxToolkit REQUIRED)
find_package(TilanuxFiles REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(ICU REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

# ---------------------------------------------------------------------------
# tilanux-mountd: phones, servers and disk images mounted with FUSE, so their
# files are local paths to everything else.
# ---------------------------------------------------------------------------
pkg_check_modules(Fuse3 REQUIRED IMPORTED_TARGET fuse3)
pkg_check_modules(LibSsh REQUIRED IMPORTED_TARGET libssh)
pkg_check_modules(SmbClient REQUIRED IMPORTED_TARGET smbclient)
pkg_check_modules(LibMtp REQUIRED IMPORTED_TARGET libmtp)
pkg_check_modules(LibUdev REQUIRED IMPORTED_TARGET libudev)
# Disk image chunks: zlib, bzip2, LZMA and LZFSE.
find_package(ZLIB REQUIRED)
find_package(BZip2 REQUIRED)
pkg_check_modules(LibLzma REQUIRED IMPORTED_TARGET liblzma)
find_path(LZFSE_INCLUDE_DIR lzfse.h REQUIRED)
find_library(LZFSE_LIBRARY lzfse REQUIRED)

add_library(mountd-core STATIC
    mountd/apfs.cpp
    mountd/decmpfs.cpp
    mountd/diskimage.cpp
    mountd/diskimagebackend.cpp
    mountd/fusemount.cpp
    mountd/hfsplus.cpp
    mountd/keyring.cpp
    mountd/mountservice.cpp
    mountd/mtpbackend.cpp
    mountd/mtpmonitor.cpp
    mountd/remoteurl.cpp
    mountd/sftpbackend.cpp
    mountd/smbbackend.cpp
)
target_include_directories(mountd-core PUBLIC mountd)
target_include_directories(mountd-core PUBLIC ${LZFSE_INCLUDE_DIR})
target_link_libraries(mountd-core PUBLIC
    Tilanux::ToolkitBase
    PkgConfig::Fuse3
    PkgConfig::LibSsh
    PkgConfig::SmbClient
    PkgConfig::LibMtp
    PkgConfig::LibUdev
    PkgConfig::ICU
    ZLIB::ZLIB
    BZip2::BZip2
    PkgConfig::LibLzma
    ${LZFSE_LIBRARY}
)

add_executable(tilanux-mountd mountd/main.cpp)
target_link_libraries(tilanux-mountd PRIVATE mountd-core)

configure_file(mountd/org.tilanux.Mounts1.service.in org.tilanux.Mounts1.service @ONLY)

install(TARGETS tilanux-mountd RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Mounts1.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

# ---------------------------------------------------------------------------
# tilanux-filemanager-daemon: file operations that outlive the windows,
# org.tilanux.FileOperations.
# ---------------------------------------------------------------------------
find_path(LIBZIP_INCLUDE_DIR zip.h)
find_library(LIBZIP_LIBRARY NAMES zip)
if(NOT LIBZIP_INCLUDE_DIR OR NOT LIBZIP_LIBRARY)
    message(FATAL_ERROR "libzip development files are required to build filemanager")
endif()
pkg_check_modules(LibArchive REQUIRED IMPORTED_TARGET libarchive)

add_library(fileoperations-core STATIC
    daemon/archivejob.cpp
    daemon/daemontask.cpp
    daemon/fileoperationsservice.cpp
)
target_include_directories(fileoperations-core PUBLIC ${PROJECT_SOURCE_DIR} daemon ${LIBZIP_INCLUDE_DIR})
target_link_libraries(fileoperations-core PUBLIC Tilanux::ToolkitBase Tilanux::Files ${LIBZIP_LIBRARY}
                      PkgConfig::LibArchive)

add_executable(tilanux-filemanager-daemon daemon/main.cpp)
target_link_libraries(tilanux-filemanager-daemon PRIVATE fileoperations-core)

configure_file(daemon/org.tilanux.FileOperations.service.in org.tilanux.FileOperations.service @ONLY)
install(TARGETS tilanux-filemanager-daemon RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileOperations.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

# ---------------------------------------------------------------------------
# The file manager's models: listing, sorting, selection, file operations
# through the daemon. No UI beyond the clipboard.
# ---------------------------------------------------------------------------
add_library(fm-core STATIC
    src/core/config.cpp
    src/core/dates.cpp
    src/core/dsstore.cpp
    src/core/fileitem.cpp
    src/core/launcher.cpp
    src/core/lister.cpp
    src/core/notifications.cpp
    src/core/preferences.cpp
    src/core/previewkeys.cpp
    src/core/standardfolders.cpp
    src/core/mounts.cpp
    src/core/thumbnails.cpp
    src/model/foldercontents.cpp
    src/model/foldermodel.cpp
    src/model/foldersizecache.cpp
    src/model/pathbarmodel.cpp
    src/model/pathhistory.cpp
    src/model/places.cpp
    src/model/positioner.cpp
    src/ops/operations.cpp
)
target_include_directories(fm-core PUBLIC src)
target_link_libraries(fm-core PUBLIC Tilanux::Toolkit Tilanux::Files Tilanux::FilesThumbnails)

# The browser window, its views and dialogs.
add_library(fm-ui STATIC
    src/views/colors.cpp
    src/views/completionpopup.cpp
    src/views/foldermenu.cpp
    src/views/folderpage.cpp
    src/views/folderview.cpp
    src/views/folderwindow.cpp
    src/views/gridview.cpp
    src/views/icongridview.cpp
    src/views/listview.cpp
    src/views/pathbar.cpp
    src/views/previewclient.cpp
    src/views/renameeditor.cpp
    src/views/sidebar.cpp
    src/views/style.cpp
    src/dialogs/archivepassworddialog.cpp
    src/dialogs/archivepasswordprompt.cpp
    src/dialogs/framelessdialog.cpp
    src/dialogs/iotaskdialog.cpp
    src/dialogs/openwithdialog.cpp
    src/dialogs/progressrow.cpp
    src/dialogs/propertiesdialog.cpp
    src/dialogs/serverdialogs.cpp
    src/dialogs/unlockdialog.cpp
    src/chooser/chooserwindow.cpp
    src/desktop/desktopview.cpp
    src/desktop/desktopwindow.cpp
    src/chooser/filechooser.cpp
    src/preview/fontpreview.cpp
    src/preview/previewcontroller.cpp
    src/preview/previewwindow.cpp
)
target_link_libraries(fm-ui PUBLIC fm-core PkgConfig::ICU)

add_executable(tilanux-filemanager
    src/app/application.cpp
    src/app/chooserservice.cpp
    src/app/dialogs.cpp
    src/app/main.cpp
    src/app/previewservice.cpp
)
target_link_libraries(tilanux-filemanager PRIVATE fm-ui)
install(TARGETS tilanux-filemanager RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
configure_file(data/org.tilanux.FileManager1.service.in org.tilanux.FileManager1.service @ONLY)
configure_file(data/org.tilanux.FilePreview.service.in org.tilanux.FilePreview.service @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileManager1.service
              ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FilePreview.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)
install(FILES data/60-tilanux-filemanager.rules DESTINATION ${CMAKE_INSTALL_DATADIR}/polkit-1/rules.d)

tilanux_add_translations(tilanux-filemanager SOURCES src daemon mountd
                          DESKTOP_FILES data/tilanux-filemanager.desktop)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-filemanager.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

# The application's AppStream metainfo, so the software catalog
# (the App Store) describes it.
install(FILES data/org.tilanux.files.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
