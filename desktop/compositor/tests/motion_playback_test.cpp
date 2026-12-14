// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <chrono>

#include "shell/wallpaper/motion_playback_policy.h"
#include "shell/wallpaper/playback_clock.h"

using namespace std::chrono_literals;
using tilanux::shell::MotionConditions;
using tilanux::shell::MotionDecision;
using tilanux::shell::PlaybackClock;

namespace {

PlaybackClock::Time at(std::chrono::nanoseconds time)
{
    return PlaybackClock::Time(time);
}

} // namespace

TEST(PlaybackClockTest, StartsAtRestAndStaysThere)
{
    PlaybackClock clock;
    EXPECT_TRUE(clock.isStationary(at(0s)));
    EXPECT_EQ(clock.position(at(10s)), 0ns);
    EXPECT_FALSE(clock.timeOf(1ms, at(0s)));
}

// From rest, the rate eases from 0 to 1 over the ramp and the position covers
// half the ramp's length by its end, then advances in real time.
TEST(PlaybackClockTest, GathersPaceSmoothly)
{
    PlaybackClock clock;
    clock.play(at(1s), 1s);
    EXPECT_DOUBLE_EQ(clock.rate(at(1s)), 0);
    EXPECT_NEAR(clock.rate(at(1500ms)), 0.5, 1e-9);
    EXPECT_DOUBLE_EQ(clock.rate(at(2s)), 1);
    EXPECT_EQ(clock.position(at(2s)), 500ms);
    EXPECT_EQ(clock.position(at(3s)), 1500ms);
    EXPECT_FALSE(clock.isStationary(at(3s)));
    // Monotonic, and with no jump anywhere in the ramp.
    std::chrono::nanoseconds last {0};
    for (std::chrono::nanoseconds t = 1s; t <= 2s; t += 10ms) {
        const auto position = clock.position(at(t));
        EXPECT_GE(position, last);
        EXPECT_LE(position - last, 11ms);
        last = position;
    }
}

// Stopping eases the rate to 0 and lands on the resting position it predicts;
// resuming continues from there, not from the start of the asset.
TEST(PlaybackClockTest, SettlesOnAFrameAndResumesFromIt)
{
    PlaybackClock clock;
    clock.play(at(0s), 0ns);
    EXPECT_EQ(clock.position(at(10s)), 10s);
    clock.stop(at(10s), 2s);
    EXPECT_DOUBLE_EQ(clock.rate(at(10s)), 1);
    ASSERT_TRUE(clock.restingPosition());
    EXPECT_EQ(*clock.restingPosition(), 11s);
    EXPECT_EQ(*clock.restingTime(), at(12s));
    EXPECT_FALSE(clock.isStationary(at(11s)));
    EXPECT_TRUE(clock.isStationary(at(12s)));
    EXPECT_EQ(clock.position(at(12s)), 11s);
    EXPECT_EQ(clock.position(at(60s)), 11s);

    clock.play(at(60s), 1s);
    EXPECT_EQ(clock.position(at(60s)), 11s);
    EXPECT_EQ(clock.position(at(62s)), 11s + 500ms + 1s);
}

// A stop during acceleration starts from the rate reached, so the timeline
// never reverses or jumps.
TEST(PlaybackClockTest, ReversingARampKeepsTheTimelineContinuous)
{
    PlaybackClock clock;
    clock.play(at(0s), 2s);
    const auto before = clock.position(at(1s));
    const double rate = clock.rate(at(1s));
    clock.stop(at(1s), 2s);
    EXPECT_EQ(clock.position(at(1s)), before);
    EXPECT_DOUBLE_EQ(clock.rate(at(1s)), rate);
    EXPECT_GE(clock.position(at(2s)), before);
    EXPECT_TRUE(clock.isStationary(at(3s)));
}

// The frame schedule: when the timeline reaches a presentation time, and that
// it never reaches one past where it comes to rest.
TEST(PlaybackClockTest, FindsWhenAPositionIsReached)
{
    PlaybackClock clock;
    clock.play(at(0s), 1s);
    const auto during = clock.timeOf(250ms, at(0s));
    ASSERT_TRUE(during);
    EXPECT_GE(clock.position(*during), 250ms);
    EXPECT_LT(clock.position(*during - 2us), 250ms);
    const auto after = clock.timeOf(3s, at(0s));
    ASSERT_TRUE(after);
    EXPECT_EQ(*after, at(3500ms));

    clock.stop(at(4s), 1s);
    const auto rest = *clock.restingPosition();
    EXPECT_TRUE(clock.timeOf(rest - 1ms, at(4s)));
    EXPECT_FALSE(clock.timeOf(rest + 1ms, at(4s)));
}

TEST(PlaybackClockTest, AZeroRampStopsAtOnce)
{
    PlaybackClock clock;
    clock.play(at(0s), 0ns);
    clock.stop(at(5s), 0ns);
    EXPECT_TRUE(clock.isStationary(at(5s)));
    EXPECT_EQ(clock.position(at(9s)), 5s);
}

TEST(MotionPolicyTest, TheDesktopPlaysOnlyWhenIdleUncoveredAndUninhibited)
{
    MotionConditions conditions;
    conditions.asset = true;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Settle);
    conditions.idle = true;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Play);
    conditions.idleInhibited = true;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Settle);
    conditions.idleInhibited = false;
    conditions.wallpaperVisible = false;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Settle);
}

TEST(MotionPolicyTest, TheLockScreenPlaysWhileTheDisplayIsOn)
{
    MotionConditions conditions;
    conditions.asset = true;
    conditions.locked = true;
    conditions.idle = false;
    conditions.idleInhibited = true;
    conditions.wallpaperVisible = false;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Play);
    conditions.displaysOn = false;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Halt);
}

TEST(MotionPolicyTest, PreferencesAndPowerSettleAndAbsenceHalts)
{
    MotionConditions conditions;
    conditions.asset = true;
    conditions.idle = true;
    conditions.animationEnabled = false;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Settle);
    conditions.animationEnabled = true;
    conditions.powerSaving = true;
    EXPECT_EQ(decideMotion(conditions), MotionDecision::Settle);
    conditions.powerSaving = false;
    for (bool MotionConditions::*halting : {&MotionConditions::suspended}) {
        MotionConditions halted = conditions;
        halted.*halting = true;
        EXPECT_EQ(decideMotion(halted), MotionDecision::Halt);
    }
    for (bool MotionConditions::*required :
         {&MotionConditions::asset, &MotionConditions::decoderAvailable, &MotionConditions::sessionActive}) {
        MotionConditions halted = conditions;
        halted.*required = false;
        EXPECT_EQ(decideMotion(halted), MotionDecision::Halt);
    }
}
