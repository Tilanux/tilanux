# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

add_executable(tilanux-setup-assistant Assistant.cpp Setup.h)
target_link_libraries(tilanux-setup-assistant PRIVATE tilanux-window-server tilanux-network-panel)

find_package(nlohmann_json REQUIRED)
pkg_check_modules(SetupStorage REQUIRED IMPORTED_TARGET blkid libacl)
add_executable(tilanux-first-start Controller.cpp Account.cpp State.cpp State.h Setup.h)
target_include_directories(tilanux-first-start PRIVATE ../WindowServer/src)
target_link_libraries(tilanux-first-start PRIVATE Tilanux::Foundation PkgConfig::SetupStorage nlohmann_json::nlohmann_json)
install(TARGETS tilanux-setup-assistant tilanux-first-start RUNTIME DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})

find_package(Gettext REQUIRED)
gettext_process_po_files(fr ALL INSTALL_DESTINATION ${CMAKE_INSTALL_LOCALEDIR} PO_FILES po/tilanux-setup.po)
