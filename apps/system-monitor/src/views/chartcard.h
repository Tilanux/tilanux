// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "components.h"

#include <cstdint>
#include <string>
#include <vector>

class HistoryGraph;

namespace titanium::ui {
class ColumnLayout;
}

// A resource's minute of history at full width, with its current value.
class ChartCard : public Plate
{
public:
    ChartCard();

    void setTitle(std::string title);
    void setValue(std::string value);
    void setSubtitle(std::string subtitle);
    void setColors(titanium::ui::Color primary, titanium::ui::Color secondary);
    void setSeries(std::vector<double> values, std::vector<double> secondaryValues, std::vector<int64_t> timestamps,
                   int64_t duration);
    void setMaximum(double maximum);
    // Unset: 100 % for a fixed maximum, the scale's rate otherwise.
    void setScaleLabel(std::string label);
    void setLegends(std::string primary, std::string secondary);
    void setDurationText(std::string text);

    HistoryGraph* graph() const { return m_graph; }

    titanium::ui::SizeF sizeHint() const override { return {0, 276}; }

protected:
    void layout() override;

private:
    void updateScale();

    titanium::ui::ColumnLayout* m_column;
    titanium::ui::Label* m_title;
    titanium::ui::Label* m_value;
    titanium::ui::Label* m_subtitle;
    titanium::ui::Label* m_scale;
    HistoryGraph* m_graph;
    titanium::ui::Label* m_duration;
    titanium::ui::Label* m_primaryLegend;
    titanium::ui::Label* m_secondaryLegend;
    titanium::ui::Label* m_now;
    std::string m_scaleText;
    double m_maximum = 100;
    titanium::ui::Color m_primary;
    titanium::ui::Color m_secondary;
};
