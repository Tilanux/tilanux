add_library(tilanux-desktop-dock STATIC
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
target_link_libraries(tilanux-desktop-dock PUBLIC tilanux-desktop-common)
