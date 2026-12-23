# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-application-tracking STATIC
    ApplicationBadges.cpp
    ApplicationBadges.h
    Applications.cpp
    Applications.h
    CountBadge.cpp
    CountBadge.h
    RunningApplications.cpp
    RunningApplications.h
    TaskManager.cpp
    TaskManager.h
    TaskWindows.h
    WmTaskWindows.cpp
    WmTaskWindows.h
)
target_link_libraries(tilanux-shell-application-tracking PUBLIC Tilanux::System tilanux-runtime tilanux-wm
    Tilanux::LaunchServices Tilanux::UI PkgConfig::TitleText)
