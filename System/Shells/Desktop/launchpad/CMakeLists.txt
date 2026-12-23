# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-launchpad STATIC
    Launchpad.cpp
    Launchpad.h
    LaunchpadModel.cpp
    LaunchpadModel.h
    SyncedList.h
)
target_link_libraries(tilanux-shell-launchpad PUBLIC tilanux-shell-dock)

add_library(tilanux-shell-launchpad-view STATIC
    LaunchpadCell.cpp
    LaunchpadCell.h
    LaunchpadFolderView.cpp
    LaunchpadFolderView.h
    LaunchpadMetrics.cpp
    LaunchpadMetrics.h
    LaunchpadPageIndicator.cpp
    LaunchpadPageIndicator.h
    LaunchpadSearchField.cpp
    LaunchpadSearchField.h
    LaunchpadTween.h
    LaunchpadView.cpp
    LaunchpadView.h
    LaunchpadWallpaper.cpp
    LaunchpadWallpaper.h
    LaunchpadWindow.cpp
    LaunchpadWindow.h
)
target_link_libraries(tilanux-shell-launchpad-view PUBLIC tilanux-shell-hosting tilanux-shell-launchpad
    tilanux-shell-wallpaper tilanux-shell-file-theme-icon)
