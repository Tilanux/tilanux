// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SCENE_WALLPAPER_NODE_H_
#define TILANUX_SCENE_WALLPAPER_NODE_H_

#include <memory>
#include <optional>
#include <vector>

#include "scene/Node.h"
#include "ui/Bitmap.h"

namespace tilanux::render {
class VideoFrame;
}

namespace tilanux::scene {

class WallpaperNode final : public Node
{
public:
    WallpaperNode();
    ~WallpaperNode() override;

    // Premultiplied 0xAARRGGBB covering the node; null shows the colour instead.
    void setPicture(const ui::Bitmap &picture);
    const ui::Bitmap &picture() const { return m_picture; }
    void setColor(const render::Color &color);
    render::Color color() const { return m_color; }

    // A motion wallpaper's frame, drawn over the picture (its poster) with the
    // picture's cover crop; null shows the picture. A renderer other than the
    // one the frame was imported on draws the picture instead.
    void setMotionFrame(std::shared_ptr<const render::VideoFrame> frame);
    const std::shared_ptr<const render::VideoFrame> &motionFrame() const { return m_motionFrame; }

    // `height` is in logical pixels.
    struct Gradient {
        ui::Color color;
        int height = 0;

        bool operator==(const Gradient &) const = default;
    };
    void setGradient(std::optional<Gradient> gradient);
    const std::optional<Gradient> &gradient() const { return m_gradient; }

    void renderMapped(render::Renderer &renderer, const base::RectF &target) const;

    Content content() const override { return Content::Opaque; }
    bool acceptsInput(const base::PointF &) const override { return false; }
    void releaseRenderResources() override;

protected:
    void paint(render::Renderer &renderer, const base::Rect &absoluteGeometry) const override;

private:
    render::Texture *pictureTexture(render::Renderer &renderer) const;
    render::Texture *gradientTexture(render::Renderer &renderer) const;
    void paintInto(render::Renderer &renderer, const base::RectF &target, bool mapped) const;
    bool paintMotionFrame(render::Renderer &renderer, const base::RectF &target) const;
    void fenceRetiredFrames(render::Renderer &renderer) const;

    ui::Bitmap m_picture;
    std::shared_ptr<const render::VideoFrame> m_motionFrame;
    // Whether a draw has sampled the frame on show.
    mutable bool m_motionFrameDrawn = false;
    // Frames this node drew and no longer shows; the next draw fences their
    // last reads and lets them go.
    mutable std::vector<std::shared_ptr<const render::VideoFrame>> m_retiredFrames;
    render::Color m_color {0, 0, 0, 1};
    std::optional<Gradient> m_gradient;

    mutable std::unique_ptr<render::Texture> m_pictureTexture;
    mutable const render::Renderer *m_pictureRenderer = nullptr;
    mutable bool m_pictureStale = true;
    mutable std::unique_ptr<render::Texture> m_gradientTexture;
    mutable const render::Renderer *m_gradientRenderer = nullptr;
    mutable std::optional<Gradient> m_gradientDrawn;
    mutable int m_gradientRows = 0;
};

} // namespace tilanux::scene

#endif // TILANUX_SCENE_WALLPAPER_NODE_H_
