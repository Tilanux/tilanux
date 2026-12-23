// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/Canvas2d.h"
#include "ui/IconLoader.h"
#include "ui/Painter.h"
#include "ui/TextLayout.h"
#include "ui/Theme.h"

#include <cmath>
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"

namespace tilanux::ui {

Corners themeCorners()
{
    return Theme::current().continuousCorners ? Corners::Continuous : Corners::Circular;
}

void Painter::drawSvg(const std::string& file, const RectF& rect, std::optional<Color> tint)
{
    const Rect device = deviceRect(rect);
    if (device.width <= 0 || device.height <= 0)
        return;
    const sk_sp<SkImage> image = IconLoader::instance().svg(file, device.width, device.height, tint ? &*tint : nullptr);
    drawImage(image.get(), device.x, device.y);
}

void Canvas2D::drawText(TextLayout& layout, PointF origin)
{
    if (!m_canvas)
        return;
    const double scale = deviceScale();
    if (scale <= 0)
        return;
    const SkMatrix total = m_canvas->getTotalMatrix();
    const SkPoint device = total.mapPoint({SkScalar(origin.x), SkScalar(origin.y)});
    m_canvas->save();
    m_canvas->resetMatrix();
    Painter painter(m_canvas, scale);
    painter.multiplyOpacity(m_state.alpha);
    // Text keeps to the device's pixels at the space's scale; a turned
    // space turns it about its origin, a mirrored one leaves it upright.
    const double determinant = double(total.getScaleX()) * total.getScaleY() - double(total.getSkewX()) * total.getSkewY();
    const bool turned = determinant > 0 && (total.getSkewX() != 0 || total.getSkewY() != 0 || total.getScaleX() < 0);
    if (turned) {
        SkMatrix placed = SkMatrix::Translate(device.x(), device.y());
        placed.preRotate(SkRadiansToDegrees(std::atan2(total.getSkewY(), total.getScaleX())));
        m_canvas->setMatrix(placed);
        layout.draw(painter, {0, 0});
    } else {
        PointF at {device.x() / scale, device.y() / scale};
        // The layout rounds its origin and its baseline offset each on
        // their own; a fractional origin then lands the baseline a pixel off.
        if (layout.lineCount() > 0) {
            const TextLayout::Line& first = layout.lineAt(0);
            const double baseline = (first.position.y + first.ascent) * scale;
            at.y = (std::round(device.y() + baseline) - std::round(baseline)) / scale;
        }
        layout.draw(painter, at);
    }
    m_canvas->restore();
    applyMatrix();
}

} // namespace tilanux::ui
