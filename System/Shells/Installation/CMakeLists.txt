# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# The Installation role's composition and its installer connection.
add_library(tilanux-shell-installation STATIC
    InstallationComposition.cpp
    InstallationComposition.h
    InstallerConnection.cpp
    InstallerConnection.h
)
target_link_libraries(tilanux-shell-installation PUBLIC tilanux-shell-hosting)
