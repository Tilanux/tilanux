// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "decoration/window_visual_style.h"

#include <algorithm>
#include <iterator>

namespace tilanux::decoration {

namespace {

constexpr int kRadius = 12; // Logical pixels, all four corners.
constexpr double kOutlineWidthPx = 1.0;

constexpr render::Color kOutlineColor {0, 0, 0, 0.05f};
// Drawn just inside the outline; only shows on dark content.
constexpr render::Color kHighlightColor {1, 1, 1, 0.15f};
constexpr render::Color kDarkOutlineColor {0, 0, 0, 0.7f};
constexpr render::Color kDarkHighlightColor {1, 1, 1, 0.2f};
constexpr render::Color kShellOutlineColor {0, 0, 0, 0.14f};
// The dock floats over the wallpaper, so it leans on the highlight instead.
constexpr render::Color kDockOutlineColor {0, 0, 0, 0.1f};
constexpr render::Color kDockHighlightColor {1, 1, 1, 0.2f};
constexpr render::Color kDarkDockOutlineColor {0, 0, 0, 0.3f};
constexpr render::Color kDarkDockHighlightColor {1, 1, 1, 0.2f};
constexpr float kDimOpacity = 0.15f;
constexpr float kDarkDimOpacity = 0.25f;

// In the Appearance service's index order, mirroring ui::accent::entries:
// the accent's colour in the light and dark appearances and the ink that
// reads on each. The decoration renderer works in floats of its own.
struct AccentEntry
{
    render::Color light;
    render::Color dark;
    render::Color foregroundLight;
    render::Color foregroundDark;
};

constexpr render::Color accentRgb(int r, int g, int b)
{
    return {r / 255.f, g / 255.f, b / 255.f, 1};
}

constexpr AccentEntry kAccents[] = {
    {accentRgb(0x00, 0x7A, 0xFF), accentRgb(0x0A, 0x84, 0xFF), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Blue
    {accentRgb(0xFF, 0x3B, 0x30), accentRgb(0xFF, 0x45, 0x3A), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Red
    {accentRgb(0x34, 0xC7, 0x59), accentRgb(0x30, 0xD1, 0x58), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Green
    {accentRgb(0xAF, 0x52, 0xDE), accentRgb(0xBF, 0x5A, 0xF2), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Purple
    {accentRgb(0xFF, 0x2D, 0x55), accentRgb(0xFF, 0x37, 0x5F), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Pink
    {accentRgb(0xFF, 0x95, 0x00), accentRgb(0xFF, 0x9F, 0x0A), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Orange
    {accentRgb(0x8E, 0x8E, 0x93), accentRgb(0x98, 0x98, 0x9D), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0xFF, 0xFF, 0xFF)}, // Grey
    // Tilanux Silver: graphite in light, silver in dark with dark ink.
    {accentRgb(0x63, 0x63, 0x66), accentRgb(0xB8, 0xBE, 0xC7), accentRgb(0xFF, 0xFF, 0xFF), accentRgb(0x1D, 0x1D, 0x1F)},
};

// The index of the default accent (Sequoia Blue).
constexpr int kDefaultAccent = 0;

constexpr float kSnapPreviewFillAlpha = 0x40 / 255.f;
constexpr render::Color kSnapPreviewOutline {0, 0, 0, 0x14 / 255.f};
constexpr render::Color kSnapPreviewHighlight {1, 1, 1, 0x28 / 255.f};
constexpr render::Color kDarkSnapPreviewHighlight {1, 1, 1, 0x0F / 255.f};

const AccentEntry& accentEntry(int index)
{
    if (index < 0 || index >= int(std::size(kAccents)))
        index = kDefaultAccent;
    return kAccents[index];
}

} // namespace

WindowVisualStyle::WindowVisualStyle(bool dark, int accentIndex)
    : radius(kRadius)
    , outlineWidthPx(kOutlineWidthPx)
    , activeOutline(dark ? kDarkOutlineColor : kOutlineColor)
    , inactiveOutline(dark ? kDarkOutlineColor : kOutlineColor)
    , highlight(dark ? kDarkHighlightColor : kHighlightColor)
    , shellOutline(dark ? kDarkOutlineColor : kShellOutlineColor)
    , dockOutline(dark ? kDarkDockOutlineColor : kDockOutlineColor)
    , dockHighlight(dark ? kDarkDockHighlightColor : kDockHighlightColor)
    , dimOpacity(dark ? kDarkDimOpacity : kDimOpacity)
    , snapPreviewOutline(kSnapPreviewOutline)
    , snapPreviewHighlight(dark ? kDarkSnapPreviewHighlight : kSnapPreviewHighlight)
{
    // The accent follows the appearance: Silver lightens in the dark.
    snapPreviewFill = dark ? accentEntry(accentIndex).dark : accentEntry(accentIndex).light;
    snapPreviewFill.a = kSnapPreviewFillAlpha;
}

int WindowVisualStyle::radiusFor(const base::Size &size)
{
    return std::max(0, std::min({kRadius, size.width() / 2, size.height() / 2}));
}

} // namespace tilanux::decoration
