# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# The installation presentation and the live session's installer connection.
add_library(tilanux-shell-installation STATIC
    InstallationPresentation.cpp
    InstallationPresentation.h
    InstallerConnection.cpp
    InstallerConnection.h
)
target_link_libraries(tilanux-shell-installation PUBLIC tilanux-shell-hosting)
