add_library(tilanux-shell-launchpad STATIC
    launchpad.cpp
    launchpad.h
    launchpad_model.cpp
    launchpad_model.h
)
target_link_libraries(tilanux-shell-launchpad PUBLIC tilanux-shell-dock)
