# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause
#
# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.16)

project(FileServices LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxFoundation REQUIRED)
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
    mountd/Apfs.cpp
    mountd/Decmpfs.cpp
    mountd/DiskImage.cpp
    mountd/DiskImageBackend.cpp
    mountd/FuseMount.cpp
    mountd/HfsPlus.cpp
    mountd/Keyring.cpp
    mountd/MountService.cpp
    mountd/MtpBackend.cpp
    mountd/MtpMonitor.cpp
    mountd/RemoteUrl.cpp
    mountd/SftpBackend.cpp
    mountd/SmbBackend.cpp
)
target_include_directories(mountd-core PUBLIC mountd)
target_include_directories(mountd-core PUBLIC ${LZFSE_INCLUDE_DIR})
target_link_libraries(mountd-core PUBLIC
    Tilanux::Foundation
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

add_executable(tilanux-mountd mountd/Main.cpp)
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
    daemon/ArchiveJob.cpp
    daemon/DaemonTask.cpp
    daemon/FileOperationsService.cpp
)
target_include_directories(fileoperations-core PUBLIC ${PROJECT_SOURCE_DIR} daemon ${LIBZIP_INCLUDE_DIR})
target_link_libraries(fileoperations-core PUBLIC Tilanux::Foundation Tilanux::Files ${LIBZIP_LIBRARY}
                      PkgConfig::LibArchive)

add_executable(tilanux-filemanager-daemon daemon/Main.cpp)
target_link_libraries(tilanux-filemanager-daemon PRIVATE fileoperations-core)

configure_file(daemon/org.tilanux.FileOperations.service.in org.tilanux.FileOperations.service @ONLY)
install(TARGETS tilanux-filemanager-daemon RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.FileOperations.service
        DESTINATION ${CMAKE_INSTALL_DATADIR}/dbus-1/services)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
