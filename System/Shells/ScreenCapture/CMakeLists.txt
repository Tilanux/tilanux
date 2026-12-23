# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-screen-capture STATIC
    CaptureClipboard.cpp
    CaptureClipboard.h
    CaptureNotifier.cpp
    CaptureNotifier.h
    CaptureOverlay.cpp
    CaptureOverlay.h
    CaptureSettings.cpp
    CaptureSettings.h
    CaptureToolbar.cpp
    CaptureToolbar.h
    ScreenCapture.cpp
    ScreenCapture.h
    ScreenGrabber.cpp
    ScreenGrabber.h
    ScreenRecording.cpp
    ScreenRecording.h
)
target_link_libraries(tilanux-shell-screen-capture PUBLIC tilanux-shell-hosting tilanux-wayland
    tilanux-wayland-private-shell Tilanux::AudioClient)
