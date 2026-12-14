// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_WALLPAPER_MOTION_WALLPAPER_H_
#define TILANUX_SHELL_WALLPAPER_MOTION_WALLPAPER_H_

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>

#include "base/signal.h"
#include "base/timer.h"
#include "shell/wallpaper/motion_playback_policy.h"
#include "shell/wallpaper/playback_clock.h"

namespace tilanux::render {
class VideoFrame;
}

namespace tilanux::shell {

class MotionStream;

// The one playback of the selected motion wallpaper, for every output and
// for the lock screen: its timeline, its decoder and the frame on show.
//
// It plays only while decideMotion() says so, gathering pace from rest; when
// that ends it eases to rest on the frame shown, keeps that frame, and some
// seconds later lets the decoder go. Playing again continues from the same
// position with a new decoder. Nothing here decodes, schedules or repaints
// while the timeline is at rest, and nothing is started at all until an
// asset is selected and allowed to play: a static wallpaper costs nothing.
//
// The frame on show is shared with the nodes that draw it; consumers follow
// frameChanged.
class MotionWallpaper
{
public:
    using Time = PlaybackClock::Time;
    // Starts a stream of `path`'s frames from the unwrapped `start` position,
    // or returns null when none can be started.
    using StreamFactory = std::function<std::unique_ptr<MotionStream>(const std::string &path, int64_t start)>;

    struct Timing {
        std::chrono::nanoseconds accelerate {std::chrono::milliseconds(1200)};
        std::chrono::nanoseconds settle {std::chrono::milliseconds(1600)};
        // Play must hold this long before a decoder starts, so a moment of
        // idleness or an uncovered desktop does not start one.
        std::chrono::nanoseconds startDelay {std::chrono::seconds(1)};
        // At rest this long, the decoder goes; only the frame shown stays.
        std::chrono::nanoseconds releaseDelay {std::chrono::seconds(8)};
        std::chrono::nanoseconds idleDelay {std::chrono::seconds(30)};
    };

    explicit MotionWallpaper(StreamFactory factory);
    MotionWallpaper(StreamFactory factory, const Timing &timing);
    ~MotionWallpaper();

    MotionWallpaper(const MotionWallpaper &) = delete;
    MotionWallpaper &operator=(const MotionWallpaper &) = delete;

    // The video of the selected wallpaper; empty for a static one. A new
    // asset starts from its beginning, its poster showing until then.
    void setAsset(const std::string &path);
    const std::string &asset() const { return m_asset; }

    void setAnimationEnabled(bool enabled);
    void setIdleDelay(std::chrono::nanoseconds delay);
    void setLocked(bool locked);
    void setDisplaysOn(bool on);
    void setSuspended(bool suspended);
    void setSessionActive(bool active);
    void setIdleInhibited(bool inhibited);
    void setWallpaperVisible(bool visible);
    void setPowerSaving(bool saving);
    // Keyboard or pointer input.
    void userActivity();

    // Null while the poster stands for the asset.
    std::shared_ptr<const render::VideoFrame> frame() const { return m_current; }
    base::Signal<> frameChanged;

    const MotionConditions &conditions() const { return m_conditions; }
    MotionDecision decision() const { return decideMotion(effectiveConditions()); }
    bool isDecoding() const { return m_stream != nullptr; }
    bool isMoving() const;
    PlaybackClock::Duration position() const;

    static Time now();

private:
    MotionConditions effectiveConditions() const;
    void setCondition(bool MotionConditions::*field, bool value);
    void update();
    void beginPlaying();
    void startStream();
    void retireStream();
    void requestFrames();
    void present();
    void onIdleTimeout();
    void armIdle();

    StreamFactory m_factory;
    const Timing m_timing;
    std::string m_asset;
    MotionConditions m_conditions;
    std::chrono::nanoseconds m_idleDelay;
    Time m_lastActivity {0};
    bool m_failed = false;
    // Playing was decided and has begun; the timeline gathers pace once the
    // first frame is in.
    bool m_playing = false;
    bool m_awaitingFirstFrame = false;

    PlaybackClock m_clock;
    std::unique_ptr<MotionStream> m_stream;
    // Each stream's callbacks carry the generation they belong to; a
    // retired stream's late answers are ignored.
    uint64_t m_generation = 0;
    bool m_ready = false;
    uint32_t m_requested = 0;
    std::shared_ptr<render::VideoFrame> m_current;
    std::deque<std::shared_ptr<render::VideoFrame>> m_pending;

    base::Timer m_startTimer;
    base::Timer m_presentTimer;
    base::Timer m_releaseTimer;
    base::Timer m_idleTimer;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_WALLPAPER_MOTION_WALLPAPER_H_
