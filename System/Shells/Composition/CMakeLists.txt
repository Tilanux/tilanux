# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# Owns the components both presentations share and builds the shell for the
# compositor.
add_library(tilanux-shell-composition STATIC
    ShellComposition.cpp
    ShellComposition.h
)
target_link_libraries(tilanux-shell-composition PUBLIC tilanux-shell-hosting PRIVATE
    tilanux-shell-wallpaper
    tilanux-shell-on-screen-display
    tilanux-shell-desktop
    tilanux-shell-not-responding
    tilanux-shell-screen-capture
    tilanux-shell-authorization-prompts
    tilanux-shell-notifications
    tilanux-shell-control-center
    tilanux-shell-app-menus
    tilanux-shell-menu-bar
    tilanux-accelerators
    tilanux-keyboard-settings)
