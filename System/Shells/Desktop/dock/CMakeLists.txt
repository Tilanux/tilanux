# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-dock STATIC
    Dock.cpp
    Dock.h
    DockModel.cpp
    DockModel.h
    DockSettings.cpp
    DockSettings.h
    MinimizedWindows.cpp
    MinimizedWindows.h
    TrashMonitor.cpp
    TrashMonitor.h
)
target_link_libraries(tilanux-shell-dock PUBLIC tilanux-shell-hosting)

add_library(tilanux-shell-dock-view STATIC
    DockIcon.cpp
    DockIcon.h
    DockMagnification.cpp
    DockMagnification.h
    DockMetrics.h
    DockPresentation.cpp
    DockPresentation.h
    DockTooltip.cpp
    DockTooltip.h
    DockWindow.cpp
    DockWindow.h
    DockWindowInteraction.cpp
    DockWindowLayout.cpp
)
target_link_libraries(tilanux-shell-dock-view PUBLIC tilanux-shell-hosting tilanux-shell-dock
    tilanux-shell-file-theme-icon)
