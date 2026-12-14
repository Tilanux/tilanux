// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "render/video_frame.h"

#include <utility>

namespace tilanux::render {

// Consumers are a handful of nodes; more fences than this only means a
// consumer drew the frame and let it go many times, so they are merged early.
static constexpr size_t kMaxPendingFences = 8;

VideoFrame::VideoFrame(DmaBufAttributes attributes, std::shared_ptr<Texture> texture, const DmaBufDevice *device,
                       int64_t position, Release release)
    : m_attributes(std::move(attributes))
    , m_texture(std::move(texture))
    , m_device(device)
    , m_position(position)
    , m_release(std::move(release))
{
}

VideoFrame::~VideoFrame()
{
    // The image first: the planes must outlive it.
    m_texture.reset();
    m_attributes.planes.clear();
    if (m_release)
        m_release(SyncFence::merge(std::move(m_readFences)));
}

void VideoFrame::addReadFence(SyncFence fence) const
{
    if (!fence.isValid())
        return;
    if (m_readFences.size() >= kMaxPendingFences) {
        SyncFence merged = SyncFence::merge(std::move(m_readFences));
        m_readFences.clear();
        m_readFences.push_back(std::move(merged));
    }
    m_readFences.push_back(std::move(fence));
}

} // namespace tilanux::render
