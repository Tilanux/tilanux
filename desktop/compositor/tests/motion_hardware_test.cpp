// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <drm_fourcc.h>
#include <fcntl.h>
#include <gbm.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <vector>

#include "loop_test_util.h"
#include "media/motion_protocol.h"
#include "render/egl_renderer.h"
#include "render/video_frame.h"
#include "shell/wallpaper/motion_decoder.h"

using namespace std::chrono_literals;
using namespace tilanux;

// The production path end to end on real hardware: the compositor's
// renderer offers its NV12 layouts, the helper decodes the curated asset on
// the GPU's VA-API AV1 decoder, and the frames it sends import as textures.
// Needs TILANUX_TEST_DRM_DEVICE (as the GBM suites do) and a GPU that
// decodes AV1; skipped otherwise, which on CI runners is always.
TEST(MotionHardwareTest, TheHelperDecodesFramesTheRendererImports)
{
    const char *devicePath = std::getenv("TILANUX_TEST_DRM_DEVICE");
    if (!devicePath || !*devicePath)
        GTEST_SKIP() << "Set TILANUX_TEST_DRM_DEVICE to an accessible DRM device with AV1 decoding";
    const std::string asset = std::string(TILANUX_TEST_MOTION_ASSETS) + "/steens-clouds.mp4";
    ASSERT_TRUE(std::filesystem::exists(asset));
    const int fd = open(devicePath, O_RDWR | O_CLOEXEC);
    ASSERT_GE(fd, 0);
    struct Close {
        int fd;
        ~Close() { close(fd); }
    } closeFd {fd};
    std::unique_ptr<gbm_device, decltype(&gbm_device_destroy)> device(gbm_create_device(fd), gbm_device_destroy);
    ASSERT_TRUE(device);
    auto renderer = render::EglRenderer::create(device.get(), DRM_FORMAT_XRGB8888);
    ASSERT_TRUE(renderer);
    ASSERT_FALSE(shell::MotionDecoder::deviceArguments(*renderer).empty())
            << "the renderer offers no NV12 layout or has no render node";

    std::vector<std::shared_ptr<render::VideoFrame>> frames;
    std::optional<media::motion::Failure> failure;
    bool ready = false;
    auto decoder = shell::MotionDecoder::start(TILANUX_TEST_MOTION_DECODER, asset, renderer.get(), 0);
    ASSERT_TRUE(decoder);
    decoder->onReady = [&](std::chrono::nanoseconds duration) {
        ready = true;
        EXPECT_GT(duration, 20s);
        for (int i = 0; i < 2; ++i)
            decoder->requestFrame();
    };
    decoder->onFrame = [&](std::shared_ptr<render::VideoFrame> frame) {
        frames.push_back(std::move(frame));
        if (frames.size() < 8)
            decoder->requestFrame();
    };
    decoder->onFailed = [&](media::motion::Failure why) { failure = why; };
    ASSERT_TRUE(test::runUntil([&] { return frames.size() >= 8 || failure; }, 30s));
    ASSERT_FALSE(failure) << media::motion::describe(*failure);
    EXPECT_TRUE(ready);
    for (size_t i = 0; i < frames.size(); ++i) {
        ASSERT_TRUE(frames[i]->texture());
        EXPECT_EQ(frames[i]->size(), base::Size(1920, 1080));
        if (i > 0)
            EXPECT_GT(frames[i]->position(), frames[i - 1]->position());
    }
    // The frames outlive their decoder: their planes keep the buffers.
    decoder.reset();
    EXPECT_TRUE(frames.back()->texture());
    frames.clear();
}
