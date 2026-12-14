// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_WALLPAPER_MOTION_PLAYBACK_POLICY_H_
#define TILANUX_SHELL_WALLPAPER_MOTION_PLAYBACK_POLICY_H_

namespace tilanux::shell {

// The state of the session a motion wallpaper's playback depends on, each
// condition as its owner reports it.
struct MotionConditions {
    // A motion asset is selected and decodable, and the user lets it animate.
    bool asset = false;
    bool animationEnabled = true;
    bool decoderAvailable = true;
    // The seat is this session's (not switched away to another VT).
    bool sessionActive = true;
    bool displaysOn = true;
    bool suspended = false;
    // The power profile asks to save energy.
    bool powerSaving = false;
    // The lock screen is up.
    bool locked = false;
    // No keyboard or pointer input for the configured idle delay.
    bool idle = false;
    // A client holds an idle inhibitor: a video playing, a presentation.
    bool idleInhibited = false;
    // Some output shows the desktop wallpaper rather than a fullscreen or
    // maximized window over all of it.
    bool wallpaperVisible = true;
};

enum class MotionDecision {
    // Gather pace and play.
    Play,
    // Ease to rest on the frame shown: someone may be looking.
    Settle,
    // Stop at once: nothing is on screen to ease (display off, sleep,
    // another session on the seat) or nothing can be decoded.
    Halt,
};

// When the wallpaper animates: on the lock screen while the display is on,
// and on the desktop once the user has been idle long enough, the wallpaper
// is in view and nothing asks the session to stay awake. Activity, a covering
// window or an inhibitor settles it onto a still frame.
MotionDecision decideMotion(const MotionConditions &conditions);

} // namespace tilanux::shell

#endif // TILANUX_SHELL_WALLPAPER_MOTION_PLAYBACK_POLICY_H_
