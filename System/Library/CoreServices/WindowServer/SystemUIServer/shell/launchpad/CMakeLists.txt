add_library(tilanux-shell-launchpad STATIC
    Launchpad.cpp
    Launchpad.h
    LaunchpadModel.cpp
    LaunchpadModel.h
)
target_link_libraries(tilanux-shell-launchpad PUBLIC tilanux-shell-dock)
