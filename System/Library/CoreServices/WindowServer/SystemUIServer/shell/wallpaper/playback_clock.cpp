// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "shell/wallpaper/playback_clock.h"

#include <algorithm>
#include <cmath>

namespace tilanux::shell {

namespace {

// The smoothstep s(u) = 3u^2 - 2u^3 and its integral S(u) = u^3 - u^4 / 2;
// S(1) = 1/2, so a whole ramp covers its length at the mean of its two rates.
double ease(double u)
{
    return u * u * (3 - 2 * u);
}

double easeIntegral(double u)
{
    return u * u * u - u * u * u * u / 2;
}

} // namespace

double PlaybackClock::progress(Time now) const
{
    if (m_length.count() <= 0)
        return 1;
    return std::clamp(double((now - m_start).count()) / double(m_length.count()), 0.0, 1.0);
}

double PlaybackClock::advance(Time now) const
{
    if (now <= m_start)
        return 0;
    const double length = double(m_length.count());
    const double elapsed = double((now - m_start).count());
    if (elapsed >= length) {
        // The whole ramp, then the steady rate after it.
        return length * (m_from + (m_to - m_from) * 0.5) + (elapsed - length) * m_to;
    }
    const double u = elapsed / length;
    return length * (m_from * u + (m_to - m_from) * easeIntegral(u));
}

double PlaybackClock::rate(Time now) const
{
    return m_from + (m_to - m_from) * ease(progress(now));
}

PlaybackClock::Duration PlaybackClock::position(Time now) const
{
    return m_startPosition + Duration(int64_t(std::llround(advance(now))));
}

bool PlaybackClock::isStationary(Time now) const
{
    return m_to == 0 && progress(now) >= 1;
}

std::optional<PlaybackClock::Duration> PlaybackClock::restingPosition() const
{
    if (m_to != 0)
        return std::nullopt;
    return m_startPosition + Duration(int64_t(std::llround(double(m_length.count()) * m_from * 0.5)));
}

std::optional<PlaybackClock::Time> PlaybackClock::restingTime() const
{
    if (m_to != 0)
        return std::nullopt;
    return m_start + m_length;
}

void PlaybackClock::play(Time now, Duration ramp)
{
    m_startPosition = position(now);
    m_from = rate(now);
    m_to = 1;
    m_start = now;
    m_length = std::max(ramp, Duration(0));
}

void PlaybackClock::stop(Time now, Duration ramp)
{
    m_startPosition = position(now);
    m_from = rate(now);
    m_to = 0;
    m_start = now;
    m_length = std::max(ramp, Duration(0));
    if (m_length.count() == 0)
        m_from = 0;
}

void PlaybackClock::setPosition(Duration position)
{
    m_startPosition = position;
    m_from = 0;
    m_to = 0;
    m_length = Duration(0);
}

std::optional<PlaybackClock::Time> PlaybackClock::timeOf(Duration target, Time now) const
{
    if (position(now) >= target)
        return now;
    if (const std::optional<Duration> rest = restingPosition(); rest && *rest < target)
        return std::nullopt;
    const Time rampEnd = m_start + m_length;
    if (now >= rampEnd || position(rampEnd) < target) {
        // Reached on the steady rate after the ramp (the rate is 1 there: a
        // resting timeline short of the target returned above).
        const Time from = std::max(now, rampEnd);
        const double remaining = double((target - position(from)).count());
        return from + Duration(int64_t(std::ceil(remaining / m_to)));
    }
    // Inside the ramp the position only rises; bisect for the crossing.
    Time low = now;
    Time high = rampEnd;
    while ((high - low).count() > 1000) {
        const Time middle = low + (high - low) / 2;
        if (position(middle) >= target)
            high = middle;
        else
            low = middle;
    }
    return high;
}

} // namespace tilanux::shell
