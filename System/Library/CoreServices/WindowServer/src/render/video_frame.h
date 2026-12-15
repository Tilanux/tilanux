// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_RENDER_VIDEO_FRAME_H_
#define TILANUX_RENDER_VIDEO_FRAME_H_

#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "render/dmabuf.h"
#include "render/sync_fence.h"
#include "render/texture.h"

namespace tilanux::render {

// A decoded video frame, imported from the DMA-BUF planes its decoder exported,
// and shared by every node that shows it.
//
// Ownership: the frame owns the plane descriptors and the texture imported from
// them, and destroys the texture before it closes the descriptors, as
// DmaBufDevice requires. Each consumer that sampled the texture adds a fence
// covering its last read; when the last reference goes, the merged fence goes
// to `release`, which hands the decoder its surface back. The frame stays
// valid after its decoder has gone: the descriptors keep the buffer alive.
class VideoFrame
{
public:
    using Release = std::function<void(SyncFence fence)>;

    // `device` is the one `texture` was imported on; `position` is the frame's
    // presentation time in nanoseconds on its stream's unwrapped timeline.
    VideoFrame(DmaBufAttributes attributes, std::shared_ptr<Texture> texture, const DmaBufDevice *device,
               int64_t position, Release release);
    ~VideoFrame();

    VideoFrame(const VideoFrame &) = delete;
    VideoFrame &operator=(const VideoFrame &) = delete;

    Texture *texture() const { return m_texture.get(); }
    const DmaBufDevice *device() const { return m_device; }
    base::Size size() const { return m_attributes.size; }
    int64_t position() const { return m_position; }

    // From a consumer that has drawn the frame for the last time.
    void addReadFence(SyncFence fence) const;

private:
    DmaBufAttributes m_attributes;
    std::shared_ptr<Texture> m_texture;
    const DmaBufDevice *m_device;
    const int64_t m_position;
    Release m_release;
    mutable std::vector<SyncFence> m_readFences;
};

} // namespace tilanux::render

#endif // TILANUX_RENDER_VIDEO_FRAME_H_
