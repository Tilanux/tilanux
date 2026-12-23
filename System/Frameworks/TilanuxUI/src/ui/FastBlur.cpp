// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/FastBlur.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"

#include "ui/Bitmap.h"
#include "ui/FastBlurEffect.h"
#include "ui/MultiEffectBlur.h"
#include "ui/Painter.h"

namespace tilanux::ui {

struct FastBlurredCopy::Cache
{
    sk_sp<SkImage> image;
    double scale = 0;
    SizeF size;
    PointF phase;
    bool stale = true;
};

FastBlurredCopy::FastBlurredCopy(double radius)
    : m_radius(radius)
    , m_cache(std::make_unique<Cache>())
{
    m_holder = addChild<View>();
    m_holder->setClipsChildren(true);
}

FastBlurredCopy::~FastBlurredCopy() = default;

void FastBlurredCopy::setContentView(std::unique_ptr<View> content)
{
    if (m_content)
        m_holder->takeChild(m_content);
    m_content = content.get();
    if (content)
        m_holder->addChild(std::move(content));
    contentChanged();
    requestLayout();
}

void FastBlurredCopy::contentChanged()
{
    m_cache->stale = true;
    requestPaint();
}

void FastBlurredCopy::setRadius(double radius)
{
    if (m_radius == radius)
        return;
    m_radius = radius;
    contentChanged();
}

void FastBlurredCopy::layout()
{
    m_holder->setGeometry({});
    if (m_content)
        m_content->setGeometry(localRect());
    m_cache->stale = true;
}

void FastBlurredCopy::paint(Painter& painter)
{
    if (!m_content)
        return;
    const double scale = painter.scale();
    const SizeF size = geometry().size();
    if (size.width <= 0 || size.height <= 0)
        return;
    // The image lands on whole device pixels; the content is drawn into it
    // at the remainder, so its text rounds onto the rows it would in place.
    const PointF origin = painter.offset();
    const double left = std::round(origin.x * scale);
    const double top = std::round(origin.y * scale);
    const PointF phase {origin.x - left / scale, origin.y - top / scale};
    Cache& cache = *m_cache;
    if (cache.stale || !cache.image || scale != cache.scale || !(size == cache.size) || !(phase == cache.phase)) {
        cache.stale = false;
        cache.scale = scale;
        cache.size = size;
        cache.phase = phase;
        cache.image.reset();
        // The texture is the item's: whole logical pixels, then the scale.
        const Bitmap grabbed = m_content->grab(scale, phase);
        Bitmap texture(textureLength(size.width, scale), textureLength(size.height, scale),
                       Bitmap::Format::Argb32Premultiplied);
        for (int y = 0; y < std::min(texture.height(), grabbed.height()); ++y) {
            for (int x = 0; x < std::min(texture.width(), grabbed.width()); ++x)
                texture.setPixel(x, y, grabbed.pixel(x, y));
        }
        const Bitmap blurred = fastBlur(texture, size.width, size.height, m_radius, scale);
        const SkImageInfo info = SkImageInfo::MakeN32Premul(blurred.width(), blurred.height());
        cache.image = SkImages::RasterFromPixmapCopy(SkPixmap(info, blurred.constBits(), blurred.stride()));
    }
    if (!cache.image)
        return;
    SkPaint paint;
    paint.setAlphaf(float(painter.opacity()));
    painter.canvas()->drawImage(cache.image, SkScalar(left), SkScalar(top), SkSamplingOptions(), &paint);
}

} // namespace tilanux::ui
