// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_MEDIA_MOTION_PIPELINE_H_
#define TILANUX_MEDIA_MOTION_PIPELINE_H_

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <gst/gst.h>

#include "media/motion_protocol.h"

// The parts of tilanux-motion-decoder's GStreamer pipeline that decide what
// reaches the compositor: the caps it negotiates, the frame sink's
// allocation answer, and how a decoded sample becomes a Frame record.
namespace tilanux::media::motion {

// Frames the helper holds at once: those the compositor holds or asked for,
// and the sink's own queue. Proposed to the decoder so its surface pool
// covers them on top of its reference frames.
inline constexpr guint kSinkQueue = 2;
inline constexpr guint kHeldFrames = kMaxFramesInFlight + kSinkQueue;

// video/x-raw(memory:DMABuf), format=DMA_DRM, drm-format={the layouts},
// each given as DRM fourcc and modifier. Null when no layout names a format.
GstCaps *frameCaps(const std::vector<std::pair<uint32_t, uint64_t>> &layouts);

// Configures an appsink as the frame sink: back-pressure instead of
// dropping, no clock, and an allocation answer that accepts GstVideoMeta
// and asks for kHeldFrames buffers. A VA decoder negotiating DMA_DRM caps
// refuses a peer that does not accept GstVideoMeta, since a DMA-BUF's plane
// layout travels only in it.
void configureFrameSink(GstElement *appsink);

// The plane layout of a sample of DMA_DRM caps, its descriptors borrowed
// from the sample's memories (valid while the sample is).
struct FrameLayout {
    Failure failure = Failure::None;
    // For a failure, what was wrong, for the log.
    std::string reason;
    Message message;
    int fds[kMaxPlanes] = {-1, -1, -1, -1};
};
FrameLayout describeFrame(GstSample *sample);

} // namespace tilanux::media::motion

#endif // TILANUX_MEDIA_MOTION_PIPELINE_H_
