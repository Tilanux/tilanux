# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# The desktop presentation: the Dock, Launchpad, the clipboard picker, the
# desktop's notification UI and the Files desktop surface request.

# Application and file icons read off the main thread, for the Dock and Launchpad.
add_library(tilanux-shell-file-theme-icon STATIC
    FileThemeIcon.cpp
    FileThemeIcon.h
)
target_link_libraries(tilanux-shell-file-theme-icon PUBLIC tilanux-shell-hosting)

add_subdirectory(dock)
add_subdirectory(launchpad)

add_library(tilanux-shell-clipboard-picker STATIC
    ClipboardPicker.cpp
    ClipboardPicker.h
    ClipboardPickerView.cpp
    ClipboardPickerView.h
)
target_link_libraries(tilanux-shell-clipboard-picker PUBLIC tilanux-shell-hosting tilanux-shell-clipboard)

add_library(tilanux-shell-desktop STATIC
    DesktopPresentation.cpp
    DesktopPresentation.h
)
target_link_libraries(tilanux-shell-desktop PUBLIC tilanux-shell-hosting tilanux-shell-screen-capture PRIVATE
    tilanux-shell-wallpaper
    tilanux-shell-notifications-view
    tilanux-shell-clipboard-picker
    tilanux-shell-dock-view
    tilanux-shell-launchpad-view
    tilanux-shell-menu-bar)
