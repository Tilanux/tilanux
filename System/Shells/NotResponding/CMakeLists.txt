# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-not-responding STATIC
    NotRespondingSheets.cpp
    NotRespondingSheets.h
)
target_link_libraries(tilanux-shell-not-responding PUBLIC tilanux-shell-hosting)
