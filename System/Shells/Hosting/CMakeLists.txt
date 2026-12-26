# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# The shell host, its windows, input, drag and text input, the window
# renderer, and the helpers several shells share.
add_library(tilanux-shell-hosting STATIC
    FileThread.cpp
    FileThread.h
    ListModel.h
    ProcessIdentity.cpp
    ProcessIdentity.h
    SenderFilter.h
    Shell.cpp
    Shell.h
    ShellData.cpp
    ShellData.h
    ShellDrag.cpp
    ShellDrag.h
    ShellHost.cpp
    ShellHost.h
    ShellInput.cpp
    ShellInput.h
    ShellTextInput.cpp
    ShellTextInput.h
    ShellWindow.cpp
    ShellWindow.h
    TextMatch.cpp
    TextMatch.h
    WindowRenderer.cpp
    WindowRenderer.h
)
target_link_libraries(tilanux-shell-hosting PUBLIC tilanux-wm tilanux-input tilanux-display tilanux-decoration
    tilanux-toolkit-host tilanux-shell-application-tracking PRIVATE tilanux-wayland-shell)
target_compile_definitions(tilanux-shell-hosting PRIVATE
    TILANUX_SHELL_DATA_DIR="${CMAKE_INSTALL_FULL_DATADIR}/tilanux-compositor/shell")
