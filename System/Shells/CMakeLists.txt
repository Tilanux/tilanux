# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
#
# The embedded shells, compiled into tilanux-compositor. Each component builds
# its own static libraries; the components that compose the shell link them
# into the compositor. Headers are included as Shells/<Component>/<file>.
find_package(TilanuxClients REQUIRED COMPONENTS upower powerprofiles audio networkmanager bluez appearance
    accounts)
find_package(TilanuxSystem REQUIRED)

add_subdirectory(ApplicationTracking)
add_subdirectory(Hosting)
add_subdirectory(Wallpaper)
add_subdirectory(Clipboard)
add_subdirectory(Notifications)
add_subdirectory(Menus)
add_subdirectory(SystemIndicators)
add_subdirectory(OnScreenDisplay)
add_subdirectory(NotResponding)
add_subdirectory(ScreenCapture)
add_subdirectory(AuthorizationPrompts)
add_subdirectory(SecurePresentation)
add_subdirectory(Desktop)
add_subdirectory(Installation)
add_subdirectory(Setup)
add_subdirectory(Composition)
