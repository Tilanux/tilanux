# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# The login and lock-screen views. The authentication backends, the secure
# container and the session state stay in the compositor (tilanux-auth,
# tilanux-session).
add_library(tilanux-shell-secure-presentation STATIC
    AuthStatus.cpp
    AuthStatus.h
    AuthUI.cpp
    AuthUI.h
    AuthView.cpp
    AuthView.h
)
target_link_libraries(tilanux-shell-secure-presentation PUBLIC tilanux-auth tilanux-session tilanux-toolkit-host
    tilanux-shell-menu-items tilanux-shell-status-items tilanux-shell-wallpaper
    PRIVATE PkgConfig::TitleText Tilanux::AccountsClient)
