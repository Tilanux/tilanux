# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-on-screen-display STATIC
    LevelTrack.cpp
    LevelTrack.h
    OSD.cpp
    OSD.h
    OSDLevels.cpp
)
target_link_libraries(tilanux-shell-on-screen-display PUBLIC tilanux-shell-hosting tilanux-shell-system-status
    Tilanux::AudioClient)
