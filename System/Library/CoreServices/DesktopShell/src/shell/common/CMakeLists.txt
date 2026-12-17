add_library(tilanux-desktop-common STATIC
    ApplicationBadges.cpp
    ApplicationBadges.h
    Applications.cpp
    Applications.h
    CountBadge.cpp
    CountBadge.h
    FileThemeIcon.cpp
    FileThemeIcon.h
    ListModel.h
    MimeIcons.cpp
    MimeIcons.h
    RunningApplications.cpp
    RunningApplications.h
    SenderFilter.h
    SyncedList.h
    TaskManager.cpp
    TaskManager.h
    TaskWindows.h
    TextMatch.cpp
    TextMatch.h
    WmTaskWindows.cpp
    WmTaskWindows.h
)
find_package(TilanuxSystem REQUIRED)
target_include_directories(tilanux-desktop-common PUBLIC ${DESKTOP_SHELL_DIR}/src)
target_link_libraries(tilanux-desktop-common PUBLIC tilanux-status-items Tilanux::System tilanux-core tilanux-wm Tilanux::LaunchServices
    Tilanux::UI PkgConfig::TitleText)
