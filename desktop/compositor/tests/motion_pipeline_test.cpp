// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <drm_fourcc.h>
#include <gst/allocators/gstdmabuf.h>
#include <gst/app/gstappsink.h>
#include <gst/gst.h>
#include <gst/video/video.h>
#include <sys/mman.h>
#include <unistd.h>

#include <string>

#include "media/motion_pipeline.h"

namespace motion = tilanux::media::motion;

namespace {

constexpr uint64_t kYTiled = 0x0100000000000002;

class MotionPipelineTest : public testing::Test
{
protected:
    static void SetUpTestSuite() { gst_init(nullptr, nullptr); }
};

GstCaps *frameCapsOf(int width, int height)
{
    GstCaps *caps = motion::frameCaps({{DRM_FORMAT_NV12, kYTiled}});
    gst_caps_set_simple(caps, "drm-format", G_TYPE_STRING, "NV12:0x0100000000000002", "width", G_TYPE_INT, width,
                        "height", G_TYPE_INT, height, "framerate", GST_TYPE_FRACTION, 30, 1, nullptr);
    return caps;
}

// A buffer of DMA-BUF memories over memfds, `sizes` bytes each, with an
// NV12 video meta of the given plane offsets.
GstBuffer *dmaBufBuffer(GstAllocator *allocator, std::initializer_list<gsize> sizes, int width, int height,
                        const gsize offsets[2], const gint strides[2], bool meta = true)
{
    GstBuffer *buffer = gst_buffer_new();
    for (const gsize size : sizes) {
        const int fd = memfd_create("plane", MFD_CLOEXEC);
        EXPECT_GE(fd, 0);
        EXPECT_EQ(ftruncate(fd, off_t(size)), 0);
        gst_buffer_append_memory(buffer, gst_dmabuf_allocator_alloc(allocator, fd, size));
    }
    if (meta) {
        gsize metaOffsets[GST_VIDEO_MAX_PLANES] = {offsets[0], offsets[1]};
        gint metaStrides[GST_VIDEO_MAX_PLANES] = {strides[0], strides[1]};
        gst_buffer_add_video_meta_full(buffer, GST_VIDEO_FRAME_FLAG_NONE, GST_VIDEO_FORMAT_NV12, guint(width),
                                       guint(height), 2, metaOffsets, metaStrides);
    }
    return buffer;
}

} // namespace

// The frame sink's allocation answer is what a VA decoder negotiating
// DMA_DRM needs: GstVideoMeta accepted (without it the decoder refuses to
// negotiate: "DMABuf caps negotiated without the mandatory support of
// VideoMeta"), and a pool size covering the frames held downstream. It is
// asked through the sink pad, as the decoder asks it.
TEST_F(MotionPipelineTest, TheFrameSinkAcceptsVideoMetaAndSizesThePool)
{
    GstElement *sink = gst_element_factory_make("appsink", nullptr);
    ASSERT_TRUE(sink);
    gst_object_ref_sink(sink);
    motion::configureFrameSink(sink);
    GstCaps *caps = frameCapsOf(1920, 1080);
    GstQuery *query = gst_query_new_allocation(caps, TRUE);
    GstPad *pad = gst_element_get_static_pad(sink, "sink");
    EXPECT_TRUE(gst_pad_query(pad, query));
    EXPECT_TRUE(gst_query_find_allocation_meta(query, GST_VIDEO_META_API_TYPE, nullptr));
    ASSERT_EQ(gst_query_get_n_allocation_pools(query), 1u);
    GstBufferPool *pool = nullptr;
    guint size = 0, min = 0, max = 0;
    gst_query_parse_nth_allocation_pool(query, 0, &pool, &size, &min, &max);
    // No pool of the sink's own: the decoder keeps its VA pool.
    EXPECT_EQ(pool, nullptr);
    EXPECT_EQ(min, motion::kHeldFrames);
    EXPECT_EQ(max, 0u);
    // Nor an allocator that would take the decoder off DMA-BUF.
    EXPECT_EQ(gst_query_get_n_allocation_params(query), 0u);

    gboolean emits = TRUE;
    guint queue = 0;
    gboolean drops = TRUE;
    gboolean syncs = TRUE;
    g_object_get(sink, "emit-signals", &emits, "max-buffers", &queue, "drop", &drops, "sync", &syncs, nullptr);
    EXPECT_FALSE(emits);
    EXPECT_EQ(queue, motion::kSinkQueue);
    EXPECT_FALSE(drops);
    EXPECT_FALSE(syncs);
    gst_object_unref(pad);
    gst_query_unref(query);
    gst_caps_unref(caps);
    gst_object_unref(sink);
}

TEST_F(MotionPipelineTest, FrameCapsNameEveryOfferedLayout)
{
    EXPECT_EQ(motion::frameCaps({}), nullptr);
    GstCaps *caps = motion::frameCaps({{DRM_FORMAT_NV12, DRM_FORMAT_MOD_LINEAR}, {DRM_FORMAT_NV12, kYTiled}});
    ASSERT_TRUE(caps);
    // A list of layouts, so not fixed: the structure is checked as such.
    const GstStructure *structure = gst_caps_get_structure(caps, 0);
    EXPECT_TRUE(gst_structure_has_name(structure, "video/x-raw"));
    EXPECT_STREQ(gst_structure_get_string(structure, "format"), "DMA_DRM");
    EXPECT_TRUE(gst_caps_features_contains(gst_caps_get_features(caps, 0), GST_CAPS_FEATURE_MEMORY_DMABUF));
    const GValue *layouts = gst_structure_get_value(gst_caps_get_structure(caps, 0), "drm-format");
    ASSERT_TRUE(layouts && GST_VALUE_HOLDS_LIST(layouts));
    ASSERT_EQ(gst_value_list_get_size(layouts), 2u);
    EXPECT_STREQ(g_value_get_string(gst_value_list_get_value(layouts, 0)), "NV12");
    EXPECT_STREQ(g_value_get_string(gst_value_list_get_value(layouts, 1)), "NV12:0x0100000000000002");
    // The decoder's advertised output intersects them.
    GstCaps *decoder = gst_caps_from_string("video/x-raw(memory:DMABuf), format=DMA_DRM, "
                                            "drm-format=NV12:0x0100000000000002, width=1920, height=1080");
    EXPECT_TRUE(gst_caps_can_intersect(caps, decoder));
    gst_caps_unref(decoder);
    gst_caps_unref(caps);
}

// The VA export: both NV12 planes in one DMA-BUF, the chroma plane after the
// luma plane; each plane names that descriptor and its offset in it.
TEST_F(MotionPipelineTest, AFrameInOneMemoryNamesItsPlanes)
{
    GstAllocator *allocator = gst_dmabuf_allocator_new();
    const gsize offsets[2] = {0, 2048 * 1088};
    const gint strides[2] = {2048, 2048};
    GstBuffer *buffer = dmaBufBuffer(allocator, {2048 * 1088 * 3 / 2}, 1920, 1080, offsets, strides);
    GstCaps *caps = frameCapsOf(1920, 1080);
    GstSample *sample = gst_sample_new(buffer, caps, nullptr, nullptr);
    const motion::FrameLayout layout = motion::describeFrame(sample);
    ASSERT_EQ(layout.failure, motion::Failure::None) << layout.reason;
    EXPECT_EQ(layout.message.fourcc, uint32_t(DRM_FORMAT_NV12));
    EXPECT_EQ(layout.message.modifier, kYTiled);
    EXPECT_EQ(layout.message.width, 1920u);
    EXPECT_EQ(layout.message.height, 1080u);
    ASSERT_EQ(layout.message.planeCount, 2u);
    const int fd = gst_dmabuf_memory_get_fd(gst_buffer_peek_memory(buffer, 0));
    EXPECT_EQ(layout.fds[0], fd);
    EXPECT_EQ(layout.fds[1], fd);
    EXPECT_EQ(layout.message.offsets[0], 0u);
    EXPECT_EQ(layout.message.offsets[1], uint32_t(2048 * 1088));
    EXPECT_EQ(layout.message.strides[1], 2048u);
    gst_sample_unref(sample);
    gst_buffer_unref(buffer);
    gst_caps_unref(caps);
    gst_object_unref(allocator);
}

// One DMA-BUF per plane: the chroma plane's descriptor is the second
// memory's, at offset 0 in it.
TEST_F(MotionPipelineTest, AFrameInTwoMemoriesNamesEachDescriptor)
{
    GstAllocator *allocator = gst_dmabuf_allocator_new();
    const gsize offsets[2] = {0, 64 * 48};
    const gint strides[2] = {64, 64};
    GstBuffer *buffer = dmaBufBuffer(allocator, {64 * 48, 64 * 24}, 64, 48, offsets, strides);
    GstCaps *caps = frameCapsOf(64, 48);
    GstSample *sample = gst_sample_new(buffer, caps, nullptr, nullptr);
    const motion::FrameLayout layout = motion::describeFrame(sample);
    ASSERT_EQ(layout.failure, motion::Failure::None) << layout.reason;
    EXPECT_EQ(layout.fds[0], gst_dmabuf_memory_get_fd(gst_buffer_peek_memory(buffer, 0)));
    EXPECT_EQ(layout.fds[1], gst_dmabuf_memory_get_fd(gst_buffer_peek_memory(buffer, 1)));
    EXPECT_EQ(layout.message.offsets[1], 0u);
    gst_sample_unref(sample);
    gst_buffer_unref(buffer);
    gst_caps_unref(caps);
    gst_object_unref(allocator);
}

// What the pre-correction pipeline produced against a peer that did not
// accept GstVideoMeta: frames whose plane layout is unknown are refused as
// invalid frames, not passed on as guesses.
TEST_F(MotionPipelineTest, AFrameWithoutVideoMetaOrDmaBufIsRefused)
{
    GstAllocator *allocator = gst_dmabuf_allocator_new();
    const gsize offsets[2] = {0, 64 * 48};
    const gint strides[2] = {64, 64};
    GstCaps *caps = frameCapsOf(64, 48);

    GstBuffer *bare = dmaBufBuffer(allocator, {64 * 72}, 64, 48, offsets, strides, false);
    GstSample *sample = gst_sample_new(bare, caps, nullptr, nullptr);
    motion::FrameLayout layout = motion::describeFrame(sample);
    EXPECT_EQ(layout.failure, motion::Failure::InvalidFrame);
    EXPECT_NE(layout.reason.find("GstVideoMeta"), std::string::npos);
    gst_sample_unref(sample);
    gst_buffer_unref(bare);

    GstBuffer *system = gst_buffer_new_allocate(nullptr, 64 * 72, nullptr);
    gsize metaOffsets[GST_VIDEO_MAX_PLANES] = {0, 64 * 48};
    gint metaStrides[GST_VIDEO_MAX_PLANES] = {64, 64};
    gst_buffer_add_video_meta_full(system, GST_VIDEO_FRAME_FLAG_NONE, GST_VIDEO_FORMAT_NV12, 64, 48, 2,
                                   metaOffsets, metaStrides);
    sample = gst_sample_new(system, caps, nullptr, nullptr);
    layout = motion::describeFrame(sample);
    EXPECT_EQ(layout.failure, motion::Failure::InvalidFrame);
    EXPECT_NE(layout.reason.find("DMA-BUF"), std::string::npos);
    gst_sample_unref(sample);
    gst_buffer_unref(system);

    GstCaps *raw = gst_caps_from_string("video/x-raw, format=NV12, width=64, height=48");
    GstBuffer *rawBuffer = dmaBufBuffer(allocator, {64 * 72}, 64, 48, offsets, strides);
    sample = gst_sample_new(rawBuffer, raw, nullptr, nullptr);
    EXPECT_EQ(motion::describeFrame(sample).failure, motion::Failure::InvalidFrame);
    gst_sample_unref(sample);
    gst_buffer_unref(rawBuffer);
    gst_caps_unref(raw);

    gst_caps_unref(caps);
    gst_object_unref(allocator);
}
