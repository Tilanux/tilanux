// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "shell/wallpaper/motion_wallpaper.h"

#include <algorithm>
#include <utility>

#include "base/event_loop.h"
#include "render/video_frame.h"
#include "shell/wallpaper/motion_decoder.h"

namespace tilanux::shell {

// Decoded frames kept ahead of the one shown.
static constexpr size_t kLookahead = 2;

MotionWallpaper::Time MotionWallpaper::now()
{
    return std::chrono::duration_cast<Time>(std::chrono::steady_clock::now().time_since_epoch());
}

MotionWallpaper::MotionWallpaper(StreamFactory factory)
    : MotionWallpaper(std::move(factory), Timing {})
{
}

MotionWallpaper::MotionWallpaper(StreamFactory factory, const Timing &timing)
    : m_factory(std::move(factory))
    , m_timing(timing)
    , m_idleDelay(timing.idleDelay)
    , m_lastActivity(now())
{
    for (base::Timer *timer : {&m_startTimer, &m_presentTimer, &m_releaseTimer, &m_idleTimer})
        timer->setSingleShot(true);
    m_startTimer.onTimeout = [this] { beginPlaying(); };
    m_presentTimer.onTimeout = [this] { present(); };
    m_releaseTimer.onTimeout = [this] {
        if (m_clock.isStationary(now()))
            retireStream();
    };
    m_idleTimer.onTimeout = [this] { onIdleTimeout(); };
    armIdle();
}

MotionWallpaper::~MotionWallpaper()
{
    *m_alive = false;
    m_stream.reset();
}

MotionConditions MotionWallpaper::effectiveConditions() const
{
    MotionConditions conditions = m_conditions;
    conditions.asset = !m_asset.empty();
    conditions.decoderAvailable = !m_failed;
    return conditions;
}

bool MotionWallpaper::isMoving() const
{
    return !m_clock.isStationary(now());
}

PlaybackClock::Duration MotionWallpaper::position() const
{
    return m_clock.position(now());
}

void MotionWallpaper::setAsset(const std::string &path)
{
    if (path == m_asset)
        return;
    m_asset = path;
    retireStream();
    m_failed = false;
    m_playing = false;
    m_awaitingFirstFrame = false;
    m_clock.setPosition(PlaybackClock::Duration(0));
    m_presentTimer.stop();
    m_startTimer.stop();
    if (m_current) {
        m_current.reset();
        frameChanged();
    }
    update();
}

void MotionWallpaper::setAnimationEnabled(bool enabled)
{
    if (m_conditions.animationEnabled == enabled)
        return;
    m_conditions.animationEnabled = enabled;
    update();
}

void MotionWallpaper::setIdleDelay(std::chrono::nanoseconds delay)
{
    delay = std::max(delay, std::chrono::nanoseconds(std::chrono::seconds(1)));
    if (delay == m_idleDelay)
        return;
    m_idleDelay = delay;
    // An idle reached under the old delay stands until the next input.
    if (!m_conditions.idle) {
        m_idleTimer.stop();
        armIdle();
    }
}

void MotionWallpaper::setCondition(bool MotionConditions::*field, bool value)
{
    if (m_conditions.*field == value)
        return;
    m_conditions.*field = value;
    update();
}

void MotionWallpaper::setLocked(bool locked)
{
    setCondition(&MotionConditions::locked, locked);
}

void MotionWallpaper::setDisplaysOn(bool on)
{
    setCondition(&MotionConditions::displaysOn, on);
}

void MotionWallpaper::setSuspended(bool suspended)
{
    setCondition(&MotionConditions::suspended, suspended);
}

// Coming back to the seat reopens the render device, which can cure what a
// decoder failed on; one more attempt is made, never more until the next
// return or another asset.
void MotionWallpaper::setSessionActive(bool active)
{
    if (active && !m_conditions.sessionActive)
        m_failed = false;
    setCondition(&MotionConditions::sessionActive, active);
}

void MotionWallpaper::setIdleInhibited(bool inhibited)
{
    setCondition(&MotionConditions::idleInhibited, inhibited);
}

void MotionWallpaper::setWallpaperVisible(bool visible)
{
    setCondition(&MotionConditions::wallpaperVisible, visible);
}

void MotionWallpaper::setPowerSaving(bool saving)
{
    setCondition(&MotionConditions::powerSaving, saving);
}

// Input comes at pointer-motion rates, so this only stamps the time; the
// idle timer, armed once, compares against the stamp when it fires.
void MotionWallpaper::userActivity()
{
    m_lastActivity = now();
    if (m_conditions.idle) {
        m_conditions.idle = false;
        update();
    }
    if (!m_idleTimer.isActive())
        armIdle();
}

void MotionWallpaper::armIdle()
{
    const auto remaining = m_lastActivity + m_idleDelay - now();
    m_idleTimer.start(std::max(remaining, std::chrono::nanoseconds(std::chrono::milliseconds(1))));
}

void MotionWallpaper::onIdleTimeout()
{
    if (now() < m_lastActivity + m_idleDelay) {
        armIdle();
        return;
    }
    if (!m_conditions.idle) {
        m_conditions.idle = true;
        update();
    }
}

void MotionWallpaper::update()
{
    const Time time = now();
    switch (decision()) {
    case MotionDecision::Play:
        if (!m_playing && !m_startTimer.isActive())
            m_startTimer.start(m_timing.startDelay);
        return;
    case MotionDecision::Settle:
        m_startTimer.stop();
        if (m_playing) {
            m_playing = false;
            m_awaitingFirstFrame = false;
            m_clock.stop(time, m_timing.settle);
        }
        present();
        return;
    case MotionDecision::Halt:
        m_startTimer.stop();
        m_playing = false;
        m_awaitingFirstFrame = false;
        m_clock.stop(time, std::chrono::nanoseconds(0));
        retireStream();
        m_presentTimer.stop();
        return;
    }
}

void MotionWallpaper::beginPlaying()
{
    if (decision() != MotionDecision::Play || m_playing)
        return;
    m_playing = true;
    m_releaseTimer.stop();
    if (!m_stream)
        startStream();
    if (!m_stream)
        return;
    if (m_ready && !m_pending.empty())
        m_clock.play(now(), m_timing.accelerate);
    else
        m_awaitingFirstFrame = true;
    requestFrames();
    present();
}

void MotionWallpaper::startStream()
{
    m_ready = false;
    m_requested = 0;
    m_pending.clear();
    std::unique_ptr<MotionStream> stream = m_factory ? m_factory(m_asset, m_clock.position(now()).count()) : nullptr;
    if (!stream) {
        m_failed = true;
        m_playing = false;
        return;
    }
    const uint64_t generation = ++m_generation;
    const std::weak_ptr<bool> alive = m_alive;
    const auto current = [this, alive, generation] {
        const std::shared_ptr<bool> living = alive.lock();
        return living && *living && generation == m_generation && m_stream;
    };
    stream->onReady = [this, current](std::chrono::nanoseconds) {
        if (!current())
            return;
        m_ready = true;
        requestFrames();
    };
    stream->onFrame = [this, current](std::shared_ptr<render::VideoFrame> frame) {
        if (!current())
            return;
        m_requested = m_requested > 0 ? m_requested - 1 : 0;
        m_pending.push_back(std::move(frame));
        if (m_playing && m_awaitingFirstFrame) {
            m_awaitingFirstFrame = false;
            m_clock.play(now(), m_timing.accelerate);
        }
        present();
    };
    stream->onFailed = [this, current](media::motion::Failure) {
        if (!current())
            return;
        // Not retried for this asset: the frame shown, or its poster, stays.
        m_failed = true;
        retireStream();
        update();
    };
    m_stream = std::move(stream);
}

// The stream may be in the middle of one of its own callbacks, so it goes
// from the loop; its late answers carry a stale generation.
void MotionWallpaper::retireStream()
{
    m_releaseTimer.stop();
    m_ready = false;
    m_requested = 0;
    m_pending.clear();
    if (!m_stream)
        return;
    ++m_generation;
    std::shared_ptr<MotionStream> doomed(std::move(m_stream));
    if (base::EventLoop *loop = base::EventLoop::current())
        loop->post([doomed] {});
}

void MotionWallpaper::requestFrames()
{
    if (!m_stream || !m_ready)
        return;
    // Settling or at rest, frames past the resting point would never show;
    // playing, the timeline is about to move even while it is still at rest.
    const std::optional<PlaybackClock::Duration> rest =
            m_playing ? std::nullopt : m_clock.restingPosition();
    while (m_pending.size() + m_requested < kLookahead) {
        if (rest && !m_pending.empty() && m_pending.back()->position() >= rest->count())
            return;
        if (rest && m_clock.isStationary(now()))
            return;
        m_stream->requestFrame();
        ++m_requested;
    }
}

void MotionWallpaper::present()
{
    const Time time = now();
    const int64_t position = m_clock.position(time).count();
    bool changed = false;
    while (!m_pending.empty() && m_pending.front()->position() <= position && !m_awaitingFirstFrame) {
        m_current = std::move(m_pending.front());
        m_pending.pop_front();
        changed = true;
    }
    if (changed)
        frameChanged();
    requestFrames();

    std::optional<Time> wake;
    if (!m_pending.empty() && !m_awaitingFirstFrame)
        wake = m_clock.timeOf(PlaybackClock::Duration(m_pending.front()->position()), time);
    if (const std::optional<Time> rest = m_clock.restingTime(); rest && *rest > time)
        wake = wake ? std::min(*wake, *rest) : *rest;
    if (wake)
        m_presentTimer.start(std::max(*wake - time, std::chrono::nanoseconds(std::chrono::milliseconds(1))));
    else
        m_presentTimer.stop();

    if (m_clock.isStationary(time) && !m_playing) {
        // At rest: what is ahead will not show.
        m_pending.clear();
        if (m_stream && !m_releaseTimer.isActive())
            m_releaseTimer.start(m_timing.releaseDelay);
    }
}

} // namespace tilanux::shell
