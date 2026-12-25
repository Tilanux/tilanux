# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# The Setup role's composition, which hosts the first-boot Setup Assistant.
add_library(tilanux-shell-setup STATIC
    SetupComposition.cpp
    SetupComposition.h
)
target_link_libraries(tilanux-shell-setup PUBLIC tilanux-shell-hosting)
