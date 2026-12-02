// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ui/view.h"

#include <cstdint>
#include <optional>
#include <vector>

// The last minute of a measurement: a filled curve over a grid, and an
// optional second series as a line.
class HistoryGraph : public titanium::ui::View
{
public:
    void setValues(std::vector<double> values);
    void setSecondaryValues(std::vector<double> values);
    // Milliseconds; the newest sample is at the right edge.
    void setTimestamps(std::vector<int64_t> timestamps);
    void setDuration(int64_t duration);
    void setColor(titanium::ui::Color color);
    void setSecondaryColor(titanium::ui::Color color);
    // Unset: no grid.
    void setGridColor(std::optional<titanium::ui::Color> color);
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
        titanium::ui::PointF control1;
        titanium::ui::PointF control2;
        titanium::ui::PointF end;
    };
    // The series as drawn in the rect: its first point, then cubic segments.
    static std::vector<Segment> curve(const std::vector<titanium::ui::PointF>& points, bool curved);

protected:
    void paint(titanium::ui::Painter& painter) override;

private:
    std::vector<titanium::ui::PointF> points(const std::vector<double>& values, const titanium::ui::RectF& area,
                                             bool filled) const;

    std::vector<double> m_values;
    std::vector<double> m_secondaryValues;
    std::vector<int64_t> m_timestamps;
    int64_t m_duration = 60000;
    titanium::ui::Color m_color;
    titanium::ui::Color m_secondaryColor;
    std::optional<titanium::ui::Color> m_gridColor;
    double m_maximum = 100;
    double m_scaleFloor = 1024;
    bool m_curved = false;
    double m_lineWidth = 1.5;
};
