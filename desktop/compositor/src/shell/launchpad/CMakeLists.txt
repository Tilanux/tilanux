add_library(titanium-shell-launchpad STATIC
    launchpad.cpp
    launchpad.h
    launchpad_model.cpp
    launchpad_model.h
)
target_link_libraries(titanium-shell-launchpad PUBLIC titanium-shell-dock)
