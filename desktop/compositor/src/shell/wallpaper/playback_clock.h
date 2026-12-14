// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_WALLPAPER_PLAYBACK_CLOCK_H_
#define TILANUX_SHELL_WALLPAPER_PLAYBACK_CLOCK_H_

#include <chrono>
#include <optional>

namespace tilanux::shell {

// A motion wallpaper's timeline: a media position that advances at a rate
// between 0 (at rest) and 1 (real time), driven by a monotonic clock.
//
// Rate changes ease along a smoothstep, so the position is continuous with a
// continuous first and second derivative at either end of a ramp: playback
// gathers pace from rest and comes to rest on a frame without a jolt. A ramp
// begun while another is under way starts from the rate and position the
// timeline has at that moment. The position is unwrapped: loops count on, and
// the media position is its remainder over the asset's duration.
class PlaybackClock
{
public:
    using Duration = std::chrono::nanoseconds;
    // A point on the monotonic clock, as nanoseconds since its epoch.
    using Time = std::chrono::nanoseconds;

    // At rest at position 0.
    PlaybackClock() = default;

    // Ramps the rate to 1 over `ramp`, starting at `now`.
    void play(Time now, Duration ramp);
    // Ramps the rate to 0 over `ramp`; with a zero ramp it stops at once.
    void stop(Time now, Duration ramp);

    double rate(Time now) const;
    Duration position(Time now) const;
    // At rest, now and from now on.
    bool isStationary(Time now) const;
    // Where and when the timeline comes to rest, or nothing while it heads
    // to real time.
    std::optional<Duration> restingPosition() const;
    std::optional<Time> restingTime() const;

    // Only while stationary: where playback continues from.
    void setPosition(Duration position);

    // The first time at or after `now` that the position reaches `target`;
    // nothing when it never does (at rest short of it).
    std::optional<Time> timeOf(Duration target, Time now) const;

private:
    // The ramp in force: from `from` at `start` to `to` at `start + length`.
    Time m_start {0};
    Duration m_length {0};
    double m_from = 0;
    double m_to = 0;
    Duration m_startPosition {0};

    double progress(Time now) const;
    // The position the ramp adds by `now`, in nanoseconds.
    double advance(Time now) const;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_WALLPAPER_PLAYBACK_CLOCK_H_
