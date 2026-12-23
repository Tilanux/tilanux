# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# InstallationShell.cpp defines ShellComposition's installation members, so it
# builds in that library until the installation presentation has its own.
target_sources(tilanux-shell-composition PRIVATE InstallationShell.cpp)
