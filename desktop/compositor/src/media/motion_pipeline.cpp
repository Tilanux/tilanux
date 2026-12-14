// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "media/motion_pipeline.h"

#include <gst/allocators/gstdmabuf.h>
#include <gst/app/gstappsink.h>
#include <gst/video/video.h>

namespace tilanux::media::motion {

GstCaps *frameCaps(const std::vector<std::pair<uint32_t, uint64_t>> &layouts)
{
    GValue list = G_VALUE_INIT;
    g_value_init(&list, GST_TYPE_LIST);
    for (const auto &[fourcc, modifier] : layouts) {
        gchar *name = gst_video_dma_drm_fourcc_to_string(fourcc, modifier);
        if (!name)
            continue;
        GValue entry = G_VALUE_INIT;
        g_value_init(&entry, G_TYPE_STRING);
        g_value_take_string(&entry, name);
        gst_value_list_append_and_take_value(&list, &entry);
    }
    if (gst_value_list_get_size(&list) == 0) {
        g_value_unset(&list);
        return nullptr;
    }
    GstCaps *caps = gst_caps_new_simple("video/x-raw", "format", G_TYPE_STRING, "DMA_DRM", nullptr);
    gst_caps_set_features(caps, 0, gst_caps_features_new(GST_CAPS_FEATURE_MEMORY_DMABUF, nullptr));
    gst_caps_set_value(caps, "drm-format", &list);
    g_value_unset(&list);
    return caps;
}

// Called on the streaming thread when the decoder asks how to allocate.
// No pool and no allocator: the decoder's own VA pool stays the one that
// exports DMA-BUFs; only its size is asked for.
static gboolean proposeAllocation(GstAppSink *, GstQuery *query, gpointer)
{
    gst_query_add_allocation_meta(query, GST_VIDEO_META_API_TYPE, nullptr);
    gst_query_add_allocation_pool(query, nullptr, 0, kHeldFrames, 0);
    return TRUE;
}

void configureFrameSink(GstElement *appsink)
{
    g_object_set(appsink, "sync", FALSE, "max-buffers", kSinkQueue, "drop", FALSE, "enable-last-sample", FALSE,
                 "emit-signals", FALSE, nullptr);
    // Samples are pulled; only the allocation answer is a callback. The
    // callbacks are static, so nothing outlives the sink.
    GstAppSinkCallbacks callbacks = {};
    callbacks.propose_allocation = proposeAllocation;
    gst_app_sink_set_callbacks(GST_APP_SINK(appsink), &callbacks, nullptr, nullptr);
}

FrameLayout describeFrame(GstSample *sample)
{
    FrameLayout layout;
    const auto invalid = [&layout](const char *reason) {
        layout.failure = Failure::InvalidFrame;
        layout.reason = reason;
        return layout;
    };
    GstBuffer *buffer = sample ? gst_sample_get_buffer(sample) : nullptr;
    GstCaps *caps = sample ? gst_sample_get_caps(sample) : nullptr;
    if (!buffer || !caps)
        return invalid("a sample without a buffer or caps");
    GstVideoInfoDmaDrm drm;
    if (!gst_video_is_dma_drm_caps(caps) || !gst_video_info_dma_drm_from_caps(&drm, caps))
        return invalid("caps that are not DMA_DRM");
    const GstVideoMeta *meta = gst_buffer_get_video_meta(buffer);
    if (!meta)
        return invalid("a buffer without GstVideoMeta");
    if (meta->n_planes == 0 || meta->n_planes > kMaxPlanes || meta->width == 0 || meta->height == 0)
        return invalid("a GstVideoMeta of no or too many planes");

    Message &message = layout.message;
    message.type = uint32_t(MessageType::Frame);
    message.width = meta->width;
    message.height = meta->height;
    message.fourcc = drm.drm_fourcc;
    message.modifier = drm.drm_modifier;
    message.planeCount = meta->n_planes;
    for (guint plane = 0; plane < meta->n_planes; ++plane) {
        // A plane's offset is into the buffer as a whole; the descriptor's
        // offset is into the memory that holds it.
        guint index = 0;
        guint length = 0;
        gsize skip = 0;
        if (!gst_buffer_find_memory(buffer, meta->offset[plane], 1, &index, &length, &skip))
            return invalid("a plane outside the buffer's memory");
        GstMemory *memory = gst_buffer_peek_memory(buffer, index);
        if (!gst_is_dmabuf_memory(memory))
            return invalid("a plane not in DMA-BUF memory");
        const int fd = gst_dmabuf_memory_get_fd(memory);
        if (fd < 0)
            return invalid("a DMA-BUF memory without a descriptor");
        layout.fds[plane] = fd;
        message.offsets[plane] = uint32_t(memory->offset + skip);
        message.strides[plane] = uint32_t(meta->stride[plane]);
    }
    return layout;
}

} // namespace tilanux::media::motion
