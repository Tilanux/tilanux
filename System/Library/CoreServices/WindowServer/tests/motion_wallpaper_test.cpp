// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "loop_test_util.h"
#include "render/video_frame.h"
#include "scene/wallpaper_node.h"
#include "shell/wallpaper/motion_decoder.h"
#include "shell/wallpaper/motion_wallpaper.h"

using namespace std::chrono_literals;
using tilanux::render::SyncFence;
using tilanux::render::VideoFrame;
using tilanux::shell::MotionDecision;
using tilanux::shell::MotionStream;
using tilanux::shell::MotionWallpaper;

namespace {

// Everything the fake decoders did, kept past their own lifetime.
struct DecoderLog {
    int started = 0;
    int destroyed = 0;
    int requests = 0;
    int released = 0;
    std::vector<int64_t> starts;
};

// A decoder that answers each request with the next frame of a 30 fps,
// ten-second asset, as the helper does, after the stream reports ready.
class FakeStream final : public MotionStream
{
public:
    FakeStream(DecoderLog &log, int64_t start)
        : m_log(log)
        , m_next(start)
    {
        ++m_log.started;
        m_log.starts.push_back(start);
        tilanux::base::EventLoop::current()->post([alive = std::weak_ptr<bool>(m_alive), this] {
            if (alive.lock() && onReady)
                onReady(10s);
        });
    }
    ~FakeStream() override
    {
        ++m_log.destroyed;
        m_alive.reset();
    }

    void requestFrame() override
    {
        ++m_log.requests;
        const int64_t position = m_next;
        m_next += 33'333'333;
        tilanux::base::EventLoop::current()->post([alive = std::weak_ptr<bool>(m_alive), this, position] {
            if (!alive.lock() || !onFrame)
                return;
            DecoderLog *log = &m_log;
            onFrame(std::make_shared<VideoFrame>(tilanux::render::DmaBufAttributes {}, nullptr, nullptr, position,
                                                 [log](SyncFence) { ++log->released; }));
        });
    }

private:
    DecoderLog &m_log;
    int64_t m_next;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

MotionWallpaper::Timing fastTiming()
{
    MotionWallpaper::Timing timing;
    timing.accelerate = 100ms;
    timing.settle = 150ms;
    timing.startDelay = 20ms;
    timing.releaseDelay = 100ms;
    timing.idleDelay = 60s;
    return timing;
}

struct Fixture {
    DecoderLog log;
    MotionWallpaper motion {[this](const std::string &, int64_t start) {
                                return std::unique_ptr<MotionStream>(std::make_unique<FakeStream>(log, start));
                            },
                            fastTiming()};
};

} // namespace

// A static wallpaper, or a motion one nobody may see play, starts nothing.
TEST(MotionWallpaperTest, NothingDecodesUntilPlaybackIsAllowed)
{
    Fixture f;
    tilanux::test::runFor(50ms);
    EXPECT_EQ(f.log.started, 0);
    f.motion.setAsset("/usr/share/backgrounds/tilanux/motion/clouds.mp4");
    tilanux::test::runFor(80ms);
    EXPECT_EQ(f.motion.decision(), MotionDecision::Settle);
    EXPECT_EQ(f.log.started, 0);
    EXPECT_EQ(f.motion.frame(), nullptr);
}

// Locking plays it behind the lock screen; unlocking eases it to rest on
// the frame shown, keeps that frame and lets the decoder go; locking again
// continues from the same position.
TEST(MotionWallpaperTest, LockPlaysUnlockSettlesAndTheTimelineIsKept)
{
    Fixture f;
    f.motion.setAsset("/clouds.mp4");
    f.motion.setLocked(true);
    EXPECT_EQ(f.motion.decision(), MotionDecision::Play);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.motion.frame() != nullptr; }, 2s));
    EXPECT_EQ(f.log.started, 1);
    tilanux::test::runFor(400ms);
    EXPECT_TRUE(f.motion.isMoving());
    const int64_t playing = f.motion.frame()->position();
    EXPECT_GT(playing, 0);

    f.motion.setLocked(false);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return !f.motion.isMoving(); }, 2s));
    const auto shown = f.motion.frame();
    ASSERT_NE(shown, nullptr);
    const auto rest = f.motion.position();
    EXPECT_LE(shown->position(), rest.count());
    // The decoder goes after the release delay; the frame on show stays.
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.log.destroyed == 1; }, 2s));
    EXPECT_FALSE(f.motion.isDecoding());
    EXPECT_EQ(f.motion.frame(), shown);
    tilanux::test::runFor(100ms);
    EXPECT_EQ(f.motion.position(), rest);

    f.motion.setLocked(true);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.log.started == 2; }, 2s));
    EXPECT_EQ(f.log.starts.back(), rest.count());
}

// Bounded: never more than two frames ahead of the one shown are asked for,
// and superseded frames go back to the decoder.
TEST(MotionWallpaperTest, FramesAreBoundedAndReleased)
{
    Fixture f;
    f.motion.setAsset("/clouds.mp4");
    f.motion.setLocked(true);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.motion.frame() != nullptr; }, 2s));
    tilanux::test::runFor(500ms);
    const int shown = f.log.requests;
    EXPECT_GT(shown, 3);
    // Requests track the frames presented: a lookahead of two, not a backlog.
    EXPECT_LE(f.log.requests - f.log.released, 4);
}

// The display going off halts at once: no deceleration nobody sees, and no
// decoder left running behind a dark screen.
TEST(MotionWallpaperTest, DisplayOffHaltsImmediately)
{
    Fixture f;
    f.motion.setAsset("/clouds.mp4");
    f.motion.setLocked(true);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.motion.frame() != nullptr; }, 2s));
    f.motion.setDisplaysOn(false);
    EXPECT_EQ(f.motion.decision(), MotionDecision::Halt);
    EXPECT_FALSE(f.motion.isMoving());
    EXPECT_FALSE(f.motion.isDecoding());
    EXPECT_NE(f.motion.frame(), nullptr);
}

// Idleness, not mere quiet: the desktop plays after the delay, input settles
// it, and an idle inhibitor (a video playing) keeps it still.
TEST(MotionWallpaperTest, TheDesktopPlaysWhenIdleAndInputSettlesIt)
{
    Fixture f;
    f.motion.setAsset("/clouds.mp4");
    f.motion.setIdleDelay(1s);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.motion.conditions().idle; }, 3s));
    ASSERT_TRUE(tilanux::test::runUntil([&] { return f.motion.isMoving(); }, 2s));
    f.motion.userActivity();
    EXPECT_FALSE(f.motion.conditions().idle);
    EXPECT_EQ(f.motion.decision(), MotionDecision::Settle);
    ASSERT_TRUE(tilanux::test::runUntil([&] { return !f.motion.isMoving(); }, 2s));

    f.motion.setIdleInhibited(true);
    tilanux::test::runFor(1200ms);
    EXPECT_TRUE(f.motion.conditions().idle);
    EXPECT_EQ(f.motion.decision(), MotionDecision::Settle);
    EXPECT_FALSE(f.motion.isMoving());
}

// A decoder that cannot start leaves the poster and is not retried for the
// same asset; a new asset tries again.
TEST(MotionWallpaperTest, AnUnavailableDecoderLeavesThePoster)
{
    int attempts = 0;
    MotionWallpaper motion([&attempts](const std::string &, int64_t) {
        ++attempts;
        return std::unique_ptr<MotionStream>();
    }, fastTiming());
    motion.setAsset("/clouds.mp4");
    motion.setLocked(true);
    tilanux::test::runFor(200ms);
    EXPECT_EQ(attempts, 1);
    EXPECT_EQ(motion.frame(), nullptr);
    EXPECT_EQ(motion.decision(), MotionDecision::Halt);
    motion.setAsset("/waves.mp4");
    tilanux::test::runFor(200ms);
    EXPECT_EQ(attempts, 2);
}

// A node holds the frame it shows; a frame it never drew goes back at once
// when replaced, and selecting none frees it.
TEST(MotionWallpaperTest, ANodeReleasesFramesItNeverDrew)
{
    int released = 0;
    const auto frame = [&released](int64_t position) {
        return std::make_shared<VideoFrame>(tilanux::render::DmaBufAttributes {}, nullptr, nullptr, position,
                                            [&released](SyncFence) { ++released; });
    };
    tilanux::scene::WallpaperNode node;
    node.setMotionFrame(frame(0));
    EXPECT_EQ(released, 0);
    node.setMotionFrame(frame(1));
    EXPECT_EQ(released, 1);
    node.setMotionFrame(nullptr);
    EXPECT_EQ(released, 2);
}
