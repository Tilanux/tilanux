// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "widgets/picture.h"

#include <cmath>

#include "ui/painter.h"
#include "widgets/card.h"

using namespace titanium::ui;

namespace settings {

static constexpr char kWordmark[] = "/usr/share/titanium/wordmark.png";

static std::string &dataDirectory()
{
    static std::string directory = SETTINGS_DATA_DIR;
    return directory;
}

std::string dataPath(const std::string& name)
{
    return dataDirectory() + "/" + name;
}

void setDataDirectory(std::string directory)
{
    dataDirectory() = std::move(directory);
}

std::string wordmarkPath()
{
    return kWordmark;
}

Picture::Picture(std::string path)
    : m_path(std::move(path))
{
}

void Picture::setPath(std::string path)
{
    if (path == m_path)
        return;
    m_path = std::move(path);
    m_image = Image();
    m_decoded = false;
    requestPaint();
}

void Picture::setTint(std::optional<ColorRecipe> tint)
{
    m_tint = std::move(tint);
    requestPaint();
}

void Picture::setCornerRadius(double radius)
{
    m_radius = radius;
    requestPaint();
}

// A raster file's pixels, once; an SVG stays null, as the icon loader keeps
// its own rasterisations.
void Picture::ensureDecoded()
{
    if (m_decoded)
        return;
    m_decoded = true;
    if (!m_path.empty() && !m_path.ends_with(".svg"))
        m_image = Image::fromFile(m_path);
}

// The toolkit fits an SVG centred with its shape kept, as Qt's SVG image
// reader does at another aspect; a raster picture is fitted the same way
// here. On the pixels a rounded fill or clip of the same rect snaps to, so a
// glyph stays centred on its tile at fractional scales.
void Picture::paint(Painter& painter)
{
    if (m_path.empty())
        return;
    const RectF bounds = localRect();
    const Rect device = painter.snappedRect(bounds);
    if (device.width <= 0 || device.height <= 0)
        return;
    const double scale = painter.scale();
    const PointF offset = painter.offset();
    painter.save();
    if (m_radius > 0)
        painter.clipRoundedRect(bounds, m_radius, themeCorners());
    ensureDecoded();
    if (m_path.ends_with(".svg")) {
        painter.drawSvg(m_path,
                        {device.x / scale - offset.x, device.y / scale - offset.y, device.width / scale,
                         device.height / scale},
                        m_tint ? std::optional<Color>(m_tint->resolve()) : std::nullopt);
    } else if (!m_image.isNull()) {
        const double fit = std::min(double(device.width) / m_image.width(),
                                    double(device.height) / m_image.height());
        const double width = m_image.width() * fit;
        const double height = m_image.height() * fit;
        const Rect fitted{int(std::lround(device.x + (device.width - width) / 2)),
                          int(std::lround(device.y + (device.height - height) / 2)),
                          int(std::lround(width)), int(std::lround(height))};
        painter.drawImage(m_image, {fitted.x / scale - offset.x, fitted.y / scale - offset.y,
                                    fitted.width / scale, fitted.height / scale});
    }
    painter.restore();
}

} // namespace settings
