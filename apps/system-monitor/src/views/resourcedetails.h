// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "base/signal.h"
#include "ui/scroll_view.h"

#include <vector>

class InfoRow;
class ListCard;
class Monitor;
class SectionLabel;
namespace tilanux::resources { struct Gpu; }

namespace tilanux::ui {
class Column;
class ColumnLayout;
class GridLayout;
class Label;
class ProgressBar;
} // namespace tilanux::ui

// Scrollable device statistics beside the history graph.
class ResourceDetails : public tilanux::ui::ScrollView
{
public:
    ResourceDetails(Monitor& monitor, int page);

    void setPage(int page);
    int page() const { return m_page; }

protected:
    void layout() override;

private:
    struct Section
    {
        tilanux::ui::ColumnLayout* column = nullptr;
        SectionLabel* title = nullptr;
        ListCard* card = nullptr;
        tilanux::ui::ProgressBar* usage = nullptr;
        std::vector<InfoRow*> rows;
    };
    struct Tile;

    void rebuild();
    // The page's GPU, while it is listed.
    const tilanux::resources::Gpu* gpu() const;
    void update();
    Section addSection(tilanux::ui::View* parent, size_t rows);
    tilanux::ui::Label* addHeading(const char* text);

    Monitor& m_monitor;
    int m_page;
    tilanux::ui::Column* m_content;
    tilanux::ui::ColumnLayout* m_layout;
    tilanux::ui::GridLayout* m_cores = nullptr;
    std::vector<Tile*> m_tiles;
    ListCard* m_card = nullptr;
    std::vector<Section> m_sections;
    std::vector<Section> m_volumes;
    size_t m_built[3] = {0, 0, 0};
    tilanux::base::Subscription m_updated;
};
