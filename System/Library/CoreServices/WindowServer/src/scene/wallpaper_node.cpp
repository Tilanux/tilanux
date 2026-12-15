// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "scene/wallpaper_node.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "render/renderer.h"
#include "render/rounded_shape.h"
#include "render/texture.h"
#include "render/video_frame.h"

namespace tilanux::scene {

static double gradientStrength(double position)
{
    static constexpr double kStops[] = {1.0, 0.896, 0.648, 0.352, 0.104, 0.0};
    static constexpr int kLast = 5;
    const double at = std::clamp(position, 0.0, 1.0) * kLast;
    const int index = std::min(int(at), kLast - 1);
    const double t = at - index;
    return kStops[index] + (kStops[index + 1] - kStops[index]) * t;
}

WallpaperNode::WallpaperNode()
    : Node("wallpaper")
{
}

WallpaperNode::~WallpaperNode() = default;

void WallpaperNode::setPicture(const ui::Bitmap &picture)
{
    if (picture.isNull() && m_picture.isNull())
        return;
    m_picture = picture;
    m_pictureStale = true;
    notifyChanged();
}

void WallpaperNode::setColor(const render::Color &color)
{
    if (color.r == m_color.r && color.g == m_color.g && color.b == m_color.b && color.a == m_color.a)
        return;
    m_color = color;
    if (m_picture.isNull())
        notifyChanged();
}

// A frame shows the moment it is set; the one it replaces is kept only if a
// draw read it, until the next draw has fenced that read.
static constexpr size_t kMaxRetiredFrames = 3;

void WallpaperNode::setMotionFrame(std::shared_ptr<const render::VideoFrame> frame)
{
    if (frame == m_motionFrame)
        return;
    if (m_motionFrame && m_motionFrameDrawn) {
        m_retiredFrames.push_back(std::move(m_motionFrame));
        // A node no draw reaches fences nothing; it lets go of the oldest,
        // read longest ago.
        if (m_retiredFrames.size() > kMaxRetiredFrames)
            m_retiredFrames.erase(m_retiredFrames.begin());
    }
    m_motionFrame = std::move(frame);
    m_motionFrameDrawn = false;
    notifyChanged();
}

void WallpaperNode::setGradient(std::optional<Gradient> gradient)
{
    if (gradient == m_gradient)
        return;
    m_gradient = gradient;
    notifyChanged();
}

void WallpaperNode::releaseRenderResources()
{
    m_retiredFrames.clear();
    m_pictureTexture.reset();
    m_pictureRenderer = nullptr;
    m_pictureStale = true;
    m_gradientTexture.reset();
    m_gradientRenderer = nullptr;
    m_gradientDrawn.reset();
}

render::Texture *WallpaperNode::pictureTexture(render::Renderer &renderer) const
{
    if (m_picture.isNull())
        return nullptr;
    if (m_pictureTexture && m_pictureRenderer == &renderer && !m_pictureStale)
        return m_pictureTexture.get();
    // Premultiplied 0xAARRGGBB is BGRA in memory; drawn as XRGB, the picture
    // is opaque.
    const bool reused = m_pictureTexture && m_pictureRenderer == &renderer
            && m_pictureTexture->size() == m_picture.size()
            && renderer.updateTexture(m_pictureTexture.get(), m_picture.constBits(), int(m_picture.stride()),
                                      render::PixelFormat::Bgrx8888);
    if (!reused) {
        m_pictureTexture = render::labelled(renderer.createTexture(m_picture.size(), m_picture.constBits(),
                                                                   int(m_picture.stride()),
                                                                   render::PixelFormat::Bgrx8888),
                                            "wallpaper");
        m_pictureRenderer = m_pictureTexture ? &renderer : nullptr;
    }
    m_pictureStale = !m_pictureTexture;
    return m_pictureTexture.get();
}

render::Texture *WallpaperNode::gradientTexture(render::Renderer &renderer) const
{
    if (!m_gradient || m_gradient->height <= 0)
        return nullptr;
    const int rows = std::max(1, int(std::lround(m_gradient->height * renderer.rasterScale())));
    if (m_gradientTexture && m_gradientRenderer == &renderer && m_gradientDrawn == m_gradient
        && m_gradientRows == rows)
        return m_gradientTexture.get();
    std::vector<uint8_t> pixels(size_t(rows) * 4);
    const ui::Color color = m_gradient->color;
    for (int row = 0; row < rows; ++row) {
        const double alpha = color.a / 255.0 * gradientStrength((row + 0.5) / rows);
        uint8_t *texel = pixels.data() + size_t(row) * 4;
        texel[0] = uint8_t(std::lround(color.r * alpha));
        texel[1] = uint8_t(std::lround(color.g * alpha));
        texel[2] = uint8_t(std::lround(color.b * alpha));
        texel[3] = uint8_t(std::lround(255 * alpha));
    }
    m_gradientTexture = render::labelled(
            renderer.createTexture(base::Size(1, rows), pixels.data(), 4, render::PixelFormat::Rgba8888),
            "wallpaper gradient");
    m_gradientRenderer = m_gradientTexture ? &renderer : nullptr;
    m_gradientDrawn = m_gradient;
    m_gradientRows = rows;
    return m_gradientTexture.get();
}

void WallpaperNode::fenceRetiredFrames(render::Renderer &renderer) const
{
    if (m_retiredFrames.empty())
        return;
    // Everything this renderer issued so far, the retired frames' last reads
    // among it, is behind this fence.
    render::SyncFence fence = renderer.createReleaseFence();
    for (const std::shared_ptr<const render::VideoFrame> &frame : m_retiredFrames)
        frame->addReadFence(fence.duplicate());
    m_retiredFrames.clear();
}

// The frame covers the target as the picture does: scaled to fill it, centred,
// and clipped to it.
bool WallpaperNode::paintMotionFrame(render::Renderer &renderer, const base::RectF &target) const
{
    if (!m_motionFrame || !m_motionFrame->texture())
        return false;
    if (m_motionFrame->device() != dynamic_cast<const render::DmaBufDevice *>(&renderer))
        return false;
    const base::Size size = m_motionFrame->size();
    if (size.isEmpty() || target.isEmpty())
        return false;
    const double cover = std::max(target.width() / size.width(), target.height() / size.height());
    const double width = size.width() * cover;
    const double height = size.height() * cover;
    const base::RectF frame(target.x() + (target.width() - width) / 2, target.y() + (target.height() - height) / 2,
                            width, height);
    const bool cropped = frame != target;
    if (cropped)
        renderer.pushRoundedClip({target, 0});
    renderer.drawTextureF(m_motionFrame->texture(), frame, renderer.opacityScale);
    if (cropped)
        renderer.popRoundedClip();
    m_motionFrameDrawn = true;
    return true;
}

void WallpaperNode::paintInto(render::Renderer &renderer, const base::RectF &target, bool mapped) const
{
    const float scale = renderer.opacityScale;
    fenceRetiredFrames(renderer);
    if (paintMotionFrame(renderer, target)) {
        // The frame is opaque and covers everything the picture would.
    } else if (render::Texture *texture = pictureTexture(renderer)) {
        renderer.drawTextureF(texture, target, scale);
    } else {
        render::Color color = m_color;
        if (renderer.overwriteOpaque && color.a >= 1) {
            color.r *= scale;
            color.g *= scale;
            color.b *= scale;
        } else {
            color.a *= scale;
        }
        renderer.fillRectF(target, color);
    }

    if (render::Texture *texture = gradientTexture(renderer)) {
        const double height = mapped ? m_gradient->height * target.height() / std::max(1, geometry().height())
                                     : m_gradient->height;
        const bool black = m_gradient->color.r == 0 && m_gradient->color.g == 0 && m_gradient->color.b == 0;
        renderer.drawTextureF(texture, base::RectF(target.x(), target.y(), target.width(), height),
                              black ? 1.0f : scale);
    }
}

void WallpaperNode::paint(render::Renderer &renderer, const base::Rect &absoluteGeometry) const
{
    if (absoluteGeometry.isEmpty() || !renderer.drawsInto(absoluteGeometry))
        return;
    paintInto(renderer, base::RectF(absoluteGeometry), false);
}

void WallpaperNode::renderMapped(render::Renderer &renderer, const base::RectF &target) const
{
    if (!isVisible() || target.isEmpty())
        return;
    paintInto(renderer, target, true);
}

} // namespace tilanux::scene
