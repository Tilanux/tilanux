// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ui/HistoryGraph.h"

#include "ui/Painter.h"
#include "ui/Path.h"

#include <algorithm>
#include <cmath>

namespace tilanux::ui {

void HistoryGraph::setValues(std::vector<double> values)
{
    m_values = std::move(values);
    requestPaint();
}

void HistoryGraph::setSecondaryValues(std::vector<double> values)
{
    m_secondaryValues = std::move(values);
    requestPaint();
}

void HistoryGraph::setTimestamps(std::vector<int64_t> timestamps)
{
    m_timestamps = std::move(timestamps);
    requestPaint();
}

void HistoryGraph::setDuration(int64_t duration)
{
    if (duration <= 0 || duration == m_duration)
        return;
    m_duration = duration;
    requestPaint();
}

void HistoryGraph::setColor(Color color)
{
    m_color = color;
    requestPaint();
}

void HistoryGraph::setSecondaryColor(Color color)
{
    m_secondaryColor = color;
    requestPaint();
}

void HistoryGraph::setGridColor(std::optional<Color> color)
{
    m_gridColor = color;
    requestPaint();
}

void HistoryGraph::setMaximum(double maximum)
{
    m_maximum = maximum;
    requestPaint();
}

void HistoryGraph::setScaleFloor(double floor)
{
    m_scaleFloor = floor;
    requestPaint();
}

void HistoryGraph::setCurved(bool curved)
{
    m_curved = curved;
    requestPaint();
}

void HistoryGraph::setLineWidth(double width)
{
    m_lineWidth = width;
    requestPaint();
}

double HistoryGraph::effectiveMaximum() const
{
    if (m_maximum > 0)
        return m_maximum;
    double peak = m_scaleFloor;
    for (const auto* series : {&m_values, &m_secondaryValues}) {
        for (const double value : *series)
            if (std::isfinite(value))
                peak = std::max(peak, value);
    }
    return peak > 0 ? std::pow(2.0, std::ceil(std::log2(peak))) : 1;
}

// Monotone cubic interpolation: the curve passes through every sample and never overshoots
// between them, so it shows no peak or dip that was not measured.
std::vector<HistoryGraph::Segment> HistoryGraph::curve(const std::vector<PointF>& points, bool curved)
{
    std::vector<Segment> segments;
    const size_t count = points.size();
    if (!curved || count < 3) {
        for (size_t i = 1; i < count; ++i)
            segments.push_back({points[i - 1], points[i], points[i]});
        return segments;
    }

    std::vector<double> slopes(count - 1);
    for (size_t i = 0; i < count - 1; ++i) {
        const double dx = points[i + 1].x - points[i].x;
        slopes[i] = dx > 0 ? (points[i + 1].y - points[i].y) / dx : 0;
    }

    std::vector<double> tangents(count);
    tangents[0] = slopes[0];
    tangents[count - 1] = slopes[count - 2];
    for (size_t i = 1; i < count - 1; ++i) {
        const double before = slopes[i - 1];
        const double after = slopes[i];
        if (before * after <= 0) {
            tangents[i] = 0;
            continue;
        }
        const double h0 = points[i].x - points[i - 1].x;
        const double h1 = points[i + 1].x - points[i].x;
        const double average = (before * h1 + after * h0) / (h0 + h1);
        const double sign = before > 0 ? 1 : -1;
        tangents[i] = sign * std::min(std::min(std::abs(before), std::abs(after)) * 2, std::abs(average));
    }

    for (size_t i = 0; i < count - 1; ++i) {
        const double third = (points[i + 1].x - points[i].x) / 3;
        segments.push_back({{points[i].x + third, points[i].y + tangents[i] * third},
                            {points[i + 1].x - third, points[i + 1].y - tangents[i + 1] * third},
                            points[i + 1]});
    }
    return segments;
}

std::vector<PointF> HistoryGraph::points(const std::vector<double>& values, const RectF& area) const
{
    std::vector<PointF> result;
    const double scale = effectiveMaximum();
    if (values.size() > m_timestamps.size())
        return {};
    const size_t offset = m_timestamps.size() - values.size();
    result.reserve(values.size());
    for (size_t i = 0; i < values.size(); ++i) {
        if (!std::isfinite(values[i]) || (i && m_timestamps[offset + i] < m_timestamps[offset + i - 1]))
            return {};
        const double age = double(m_timestamps.back()) - double(m_timestamps[offset + i]);
        const double x = area.right() - area.width * age / double(m_duration);
        const double y = area.bottom() - area.height * std::clamp(values[i] / scale, 0.0, 1.0);
        result.push_back({x, y});
    }
    return result;
}

void HistoryGraph::paint(Painter& painter)
{
    const RectF area{1, 2, std::max(0.0, geometry().width - 2), std::max(0.0, geometry().height - 4)};
    if (area.width <= 0 || area.height <= 0)
        return;
    if (m_gridColor) {
        for (int i = 0; i <= 4; ++i) {
            const double y = area.y + area.height * i / 4;
            Path line;
            line.moveTo({area.x, y});
            line.lineTo({area.right(), y});
            painter.strokePath(line, *m_gridColor, 1, LineCap::Square, LineJoin::Bevel);
        }
    }

    painter.save();
    painter.clip(localRect());
    const auto draw = [&](const std::vector<double>& values, Color color, bool filled) {
        const std::vector<PointF> points = this->points(values, area);
        if (points.size() < 2)
            return;
        Path line;
        line.moveTo(points.front());
        for (const Segment& segment : curve(points, m_curved))
            line.cubicTo(segment.control1, segment.control2, segment.end);
        if (filled) {
            Path fill = line;
            fill.lineTo({points.back().x, area.bottom()});
            fill.lineTo({points.front().x, area.bottom()});
            fill.close();
            painter.fillPath(fill, LinearGradient::vertical(area, color.withAlpha(0.18), color.withAlpha(0.02)));
        }
        painter.strokePath(line, color, m_lineWidth, LineCap::Round, LineJoin::Round);
    };
    draw(m_values, m_color, true);
    draw(m_secondaryValues, m_secondaryColor, false);
    painter.restore();
}

} // namespace tilanux::ui
