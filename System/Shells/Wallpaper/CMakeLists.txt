# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-wallpaper STATIC
    BarBackdrop.cpp
    BarBackdrop.h
    MotionDecoder.cpp
    MotionDecoder.h
    MotionPlaybackPolicy.cpp
    MotionPlaybackPolicy.h
    MotionWallpaper.cpp
    MotionWallpaper.h
    PlaybackClock.cpp
    PlaybackClock.h
    Wallpaper.cpp
    Wallpaper.h
    WallpaperCache.cpp
    WallpaperCache.h
)
target_link_libraries(tilanux-shell-wallpaper PUBLIC tilanux-shell-hosting Tilanux::AppearanceClient
    tilanux-motion-protocol PRIVATE Tilanux::PowerProfilesClient PkgConfig::Libdrm)
target_compile_definitions(tilanux-shell-wallpaper PRIVATE
    TILANUX_MOTION_DECODER="${CMAKE_INSTALL_FULL_LIBEXECDIR}/tilanux-motion-decoder")
