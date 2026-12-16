# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
find_package(PkgConfig REQUIRED)
pkg_check_modules(InstallerIcu REQUIRED IMPORTED_TARGET icu-uc icu-i18n)

add_library(installer-ui STATIC
    Backend.cpp
    Backend.h
    Components.cpp
    Components.h
    InstallerWindow.cpp
    InstallerWindow.h
    Languages.cpp
    Languages.h
    TimeZones.cpp
    TimeZones.h
)
target_include_directories(installer-ui PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(installer-ui PUBLIC installer-common Tilanux::UI PRIVATE PkgConfig::InstallerIcu)

add_executable(tilanux-installer Main.cpp)
target_compile_definitions(tilanux-installer PRIVATE INSTALLER_VERSION="${PROJECT_VERSION}")
target_link_libraries(tilanux-installer PRIVATE installer-ui)

install(TARGETS tilanux-installer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
