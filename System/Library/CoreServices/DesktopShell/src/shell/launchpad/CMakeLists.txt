add_library(tilanux-desktop-launchpad STATIC
    Launchpad.cpp
    Launchpad.h
    LaunchpadModel.cpp
    LaunchpadModel.h
)
target_link_libraries(tilanux-desktop-launchpad PUBLIC tilanux-desktop-dock)
