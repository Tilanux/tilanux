// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "ui/View.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace tilanux::ui {

// Both series align to the newest timestamp. Missing timestamps leave the
// series undrawn rather than implying a sampling interval.
class HistoryGraph : public View
{
public:
    void setValues(std::vector<double> values);
    void setSecondaryValues(std::vector<double> values);
    // Milliseconds; the newest sample is at the right edge.
    void setTimestamps(std::vector<int64_t> timestamps);
    void setDuration(int64_t duration);
    void setColor(Color color);
    void setSecondaryColor(Color color);
    // Unset: no grid.
    void setGridColor(std::optional<Color> color);
    // Positive: a fixed full scale; 0 picks the next power of two above the peak.
    void setMaximum(double maximum);
    // The smallest full scale an automatic maximum may pick.
    void setScaleFloor(double floor);
    void setCurved(bool curved);
    // Logical pixels.
    void setLineWidth(double width);
    double effectiveMaximum() const;

    struct Segment
    {
        PointF control1;
        PointF control2;
        PointF end;
    };
    // The series as drawn in the rect: its first point, then cubic segments.
    static std::vector<Segment> curve(const std::vector<PointF>& points, bool curved);

protected:
    void paint(Painter& painter) override;

private:
    std::vector<PointF> points(const std::vector<double>& values, const RectF& area) const;

    std::vector<double> m_values;
    std::vector<double> m_secondaryValues;
    std::vector<int64_t> m_timestamps;
    int64_t m_duration = 60000;
    Color m_color;
    Color m_secondaryColor;
    std::optional<Color> m_gridColor;
    double m_maximum = 100;
    double m_scaleFloor = 1024;
    bool m_curved = false;
    double m_lineWidth = 1.5;
};

} // namespace tilanux::ui
