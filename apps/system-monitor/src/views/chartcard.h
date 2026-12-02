// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "components.h"

#include <cstdint>
#include <string>
#include <vector>

class HistoryGraph;

namespace tilanux::ui {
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
    void setColors(tilanux::ui::Color primary, tilanux::ui::Color secondary);
    void setSeries(std::vector<double> values, std::vector<double> secondaryValues, std::vector<int64_t> timestamps,
                   int64_t duration);
    void setMaximum(double maximum);
    // Unset: 100 % for a fixed maximum, the scale's rate otherwise.
    void setScaleLabel(std::string label);
    void setLegends(std::string primary, std::string secondary);
    void setDurationText(std::string text);

    HistoryGraph* graph() const { return m_graph; }

    tilanux::ui::SizeF sizeHint() const override { return {0, 276}; }

protected:
    void layout() override;

private:
    void updateScale();

    tilanux::ui::ColumnLayout* m_column;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_value;
    tilanux::ui::Label* m_subtitle;
    tilanux::ui::Label* m_scale;
    HistoryGraph* m_graph;
    tilanux::ui::Label* m_duration;
    tilanux::ui::Label* m_primaryLegend;
    tilanux::ui::Label* m_secondaryLegend;
    tilanux::ui::Label* m_now;
    std::string m_scaleText;
    double m_maximum = 100;
    tilanux::ui::Color m_primary;
    tilanux::ui::Color m_secondary;
};
