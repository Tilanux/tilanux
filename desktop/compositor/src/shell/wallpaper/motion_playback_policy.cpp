// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "shell/wallpaper/motion_playback_policy.h"

namespace tilanux::shell {

MotionDecision decideMotion(const MotionConditions &conditions)
{
    if (!conditions.asset || !conditions.decoderAvailable || !conditions.sessionActive || !conditions.displaysOn
        || conditions.suspended)
        return MotionDecision::Halt;
    if (!conditions.animationEnabled || conditions.powerSaving)
        return MotionDecision::Settle;
    // The lock screen covers every window, and the session's inhibitors are
    // ignored under it.
    if (conditions.locked)
        return MotionDecision::Play;
    if (conditions.idle && !conditions.idleInhibited && conditions.wallpaperVisible)
        return MotionDecision::Play;
    return MotionDecision::Settle;
}

} // namespace tilanux::shell
