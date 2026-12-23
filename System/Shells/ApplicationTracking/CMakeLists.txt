add_library(tilanux-shell-common STATIC
    ApplicationBadges.cpp
    ApplicationBadges.h
    Applications.cpp
    Applications.h
    CountBadge.cpp
    CountBadge.h
    FileThemeIcon.cpp
    FileThemeIcon.h
    FileThread.cpp
    FileThread.h
    ListModel.h
    MimeIcons.cpp
    MimeIcons.h
    RunningApplications.cpp
    RunningApplications.h
    SenderFilter.h
    SyncedList.h
    TaskManager.cpp
    TaskManager.h
    ServiceOwner.h
    TaskWindows.h
    TextMatch.cpp
    TextMatch.h
    WmTaskWindows.cpp
    WmTaskWindows.h
)
find_package(TilanuxSystem REQUIRED)
target_link_libraries(tilanux-shell-common PUBLIC Tilanux::System tilanux-core tilanux-wm Tilanux::LaunchServices
    Tilanux::UI PkgConfig::TitleText)
