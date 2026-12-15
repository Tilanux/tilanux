// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/FastBlurEffect.h"
#include "ui/MultiEffectBlur.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace tilanux::ui {

// calculateWeights: each level's share by how near it lies to the level of
// detail the radius asks for.
std::array<double, 6> fastBlurWeights(double radius)
{
    const double lod = std::sqrt(radius / 64.0) * 1.2 - 0.2;
    std::array<double, 6> weights;
    double sum = 0;
    for (size_t i = 0; i < weights.size(); ++i) {
        const double distance = std::fabs(lod - (0.1 + 0.2 * double(i)));
        weights[i] = distance >= 0.5 ? 0.0 : 1.0 - distance * 2.0;
        sum += weights[i];
    }
    for (double& weight : weights)
        weight /= sum;
    return weights;
}

// One level: the item of the logical size samples the level before it four
// times, a logical pixel away along one axis and 0.36 of one along the other,
// as fastblur_internal.vert places the taps. The texture holds eight bits.
static Texture fastBlurPass(const Texture& source, double logicalWidth, double logicalHeight, double scale)
{
    Texture result;
    result.width = textureLength(logicalWidth, scale);
    result.height = textureLength(logicalHeight, scale);
    result.pixels.assign(size_t(result.width) * size_t(result.height) * 4, 0.0f);
    const double ox = 1 / logicalWidth;
    const double oy = 1 / logicalHeight;
    const double offsets[4][2] = {
        {ox, oy * 0.36},
        {ox * 0.36, -oy},
        {-ox * 0.36, oy},
        {-ox, -oy * 0.36},
    };
    std::vector<Taps> columns;
    std::vector<Taps> rows;
    for (const auto& offset : offsets) {
        columns.emplace_back(result.width, source.width, offset[0]);
        rows.emplace_back(result.height, source.height, offset[1]);
    }
    for (int y = 0; y < result.height; ++y) {
        float* out = &result.pixels[size_t(y) * size_t(result.width) * 4];
        for (int x = 0; x < result.width; ++x, out += 4) {
            for (size_t k = 0; k < 4; ++k) {
                source.blend(columns[k].first[size_t(x)], columns[k].second[size_t(x)], columns[k].fraction[size_t(x)],
                             rows[k].first[size_t(y)], rows[k].second[size_t(y)], rows[k].fraction[size_t(y)], 0.25f,
                             out);
            }
            for (int c = 0; c < 4; ++c)
                out[c] = std::round(std::clamp(out[c], 0.0f, 1.0f) * 255.0f) / 255.0f;
        }
    }
    return result;
}

Bitmap fastBlur(const Bitmap& sourceBitmap, double logicalWidth, double logicalHeight, double radius, double scale)
{
    Texture source;
    source.width = sourceBitmap.width();
    source.height = sourceBitmap.height();
    source.pixels.resize(size_t(source.width) * size_t(source.height) * 4);
    for (int y = 0; y < source.height; ++y) {
        for (int x = 0; x < source.width; ++x) {
            const uint32_t pixel = sourceBitmap.pixel(x, y);
            float* out = &source.pixels[(size_t(y) * size_t(source.width) + size_t(x)) * 4];
            out[0] = float((pixel >> 16) & 0xff) / 255.0f;
            out[1] = float((pixel >> 8) & 0xff) / 255.0f;
            out[2] = float(pixel & 0xff) / 255.0f;
            out[3] = float(pixel >> 24) / 255.0f;
        }
    }

    const std::array<double, 6> weights = fastBlurWeights(radius);
    int levels = 0;
    for (size_t i = 0; i < weights.size(); ++i) {
        if (weights[i] > 0)
            levels = int(i);
    }
    // The first level item is the effect's size rounded up to multiples of 32;
    // its texture is the source's own, so the passes start at the second.
    double itemWidth = std::ceil(logicalWidth / 32 - 1e-9) * 32;
    double itemHeight = std::ceil(logicalHeight / 32 - 1e-9) * 32;
    std::vector<Texture> blurs;
    for (int i = 0; i < levels; ++i) {
        itemWidth /= 2;
        itemHeight /= 2;
        blurs.push_back(fastBlurPass(i == 0 ? source : blurs.back(), itemWidth, itemHeight, scale));
    }
    const SkBitmap blurred = composite(source, blurs, weights, 0, source.height);
    Bitmap result(blurred.width(), blurred.height(), Bitmap::Format::Rgba8888Premultiplied);
    for (int y = 0; y < blurred.height(); ++y)
        std::memcpy(result.scanLine(y), blurred.getAddr(0, y), size_t(blurred.width()) * 4);
    return result.converted(Bitmap::Format::Argb32Premultiplied);
}

} // namespace tilanux::ui
