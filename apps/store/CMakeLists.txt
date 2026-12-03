# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

cmake_minimum_required(VERSION 3.16)

project(tilanux-store
    VERSION 0.2.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(CTest)

find_package(TilanuxToolkit REQUIRED)
find_package(TilanuxClients REQUIRED COMPONENTS packagekit)
find_package(PkgConfig REQUIRED)

# The AppStream catalog and the Flatpak remotes are read through their own
# libraries, on the store's worker thread and the Flatpak thread.
pkg_check_modules(AppStream REQUIRED IMPORTED_TARGET appstream)
pkg_check_modules(Flatpak REQUIRED IMPORTED_TARGET flatpak)
pkg_check_modules(GLib REQUIRED IMPORTED_TARGET glib-2.0 gobject-2.0 gio-2.0)

# The installed data: the curated landing page and the Flathub
# configuration the sources page offers.
set(TILANUX_STORE_DATA_DIR ${CMAKE_INSTALL_FULL_DATADIR}/tilanux-store CACHE PATH "The store's installed data")

add_library(store-core STATIC
    src/backends/flatpakworker.cpp
    src/catalog/appstreamsource.cpp
    src/catalog/catalog.cpp
    src/catalog/descriptiontext.cpp
    src/catalog/packagekitstate.cpp
    src/catalog/recordbuilder.cpp
    src/operations/operationmanager.cpp
    src/widgets/appwidgets.cpp
    src/window/storewindow.cpp
    src/pages/appdetailspage.cpp
    src/pages/categorypage.cpp
    src/pages/discoverpage.cpp
    src/pages/downloadspage.cpp
    src/pages/installedpage.cpp
    src/pages/listpage.cpp
    src/pages/sideloadpage.cpp
    src/pages/sourcespage.cpp
    src/pages/updatespage.cpp
)
target_include_directories(store-core PUBLIC src)
target_compile_definitions(store-core PUBLIC
    TILANUX_STORE_FEATURED="${TILANUX_STORE_DATA_DIR}/featured.json"
    TILANUX_STORE_FLATHUB_REPO="${TILANUX_STORE_DATA_DIR}/flathub.flatpakrepo"
)
target_link_libraries(store-core PUBLIC
    Tilanux::Toolkit
    Tilanux::PackageKitClient
    PkgConfig::AppStream
    PkgConfig::Flatpak
    PkgConfig::GLib
)

add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE store-core)

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES
    data/featured.json
    data/flathub.flatpakrepo
    DESTINATION ${TILANUX_STORE_DATA_DIR}
)
# The same official Flathub configuration, preconfigured system-wide: a
# flatpakrepo file under remotes.d is applied once by Flatpak itself to the
# default system installation, and never re-added after a user deliberately
# removed the remote -- exactly the default the distribution wants and the
# control each user keeps.
install(FILES
    data/flathub.flatpakrepo
    DESTINATION ${CMAKE_INSTALL_FULL_DATAROOTDIR}/flatpak/remotes.d
    RENAME flathub.flatpakrepo
)
# The store's own AppStream metainfo, so the catalog it reads describes it
# too: one first-party component, found by its desktop entry.
install(FILES
    data/org.tilanux.store.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
)

tilanux_add_translations(tilanux-store SOURCES src DESKTOP_FILES tilanux-store.desktop)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/tilanux-store.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
