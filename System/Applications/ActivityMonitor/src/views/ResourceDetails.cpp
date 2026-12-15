// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "ResourceDetails.h"

#include "Components.h"
#include "Monitor.h"

#include "base/I18n.h"
#include "ui/Label.h"
#include "ui/Layout.h"
#include "ui/ProgressBar.h"
#include "ui/CellLayout.h"
#include "ui/Theme.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace tilanux::resources;

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
using tilanux::i18n::trNoop;

static constexpr double kTileWidth = 150;
static constexpr double kTileSpacing = 12;

// A logical processor's share of time, beside the history graph.
struct ResourceDetails::Tile : public Plate
{
    Tile()
        : Plate(Theme::current().smallRadius)
        , name(addLabel(this, {}, 8))
        , value(addLabel(this, {}, 8))
        , bar(addChild<ProgressBar>())
    {
        setLayoutHints({.fillWidth = true, .preferredHeight = 66});
    }

    SizeF sizeHint() const override { return {kTileWidth, 66}; }

    void layout() override
    {
        const double width = geometry().width;
        const SizeF valueSize = value->sizeHint();
        name->setGeometry({12, 12, std::max(0.0, width - 24 - valueSize.width), name->sizeHint().height});
        value->setGeometry({width - 12 - valueSize.width, 12, valueSize.width, valueSize.height});
        bar->setGeometry({12, geometry().height - 12 - 6, std::max(0.0, width - 24), 6});
    }

    Label* name;
    Label* value;
    ProgressBar* bar;
};

ResourceDetails::ResourceDetails(Monitor& monitor, int page)
    : m_monitor(monitor)
    , m_page(page)
    , m_content(setContent<Column>())
    , m_layout(m_content->addChild<ColumnLayout>())
{
    setName("resourceDetails");
    m_content->setMargins({4, 0, 10, 6});
    setBottomCornerRadius(Theme::current().windowRadius);
    m_layout->setLayoutHints({.fillWidth = true});
    m_layout->setSpacing(6);
    m_updated = m_monitor.updated.connect([this] { update(); });
    rebuild();
}

void ResourceDetails::setPage(int page)
{
    if (page == m_page)
        return;
    m_page = page;
    setScrollPosition({});
    rebuild();
}

Label* ResourceDetails::addHeading(const char* text)
{
    auto* row = m_layout->addChild<Row>();
    row->setMargins({16, 0, 0, 0});
    row->setLayoutHints({.fillWidth = true});
    return addLabel(row, text, 9, 500);
}

ResourceDetails::Section ResourceDetails::addSection(View* parent, size_t rows)
{
    Section section;
    section.column = parent->addChild<ColumnLayout>();
    section.column->setSpacing(8);
    section.column->setLayoutHints({.fillWidth = true});
    section.title = section.column->addChild<SectionLabel>();
    section.title->setLayoutHints({.fillWidth = true});
    section.card = section.column->addChild<ListCard>();
    section.card->setLayoutHints({.fillWidth = true});
    for (size_t i = 0; i < rows; ++i)
        section.rows.push_back(section.card->addRow({}));
    return section;
}

void ResourceDetails::rebuild()
{
    while (!m_layout->children().empty())
        m_layout->takeChild(m_layout->children().back().get());
    m_cores = nullptr;
    m_tiles.clear();
    m_card = nullptr;
    m_sections.clear();
    m_volumes.clear();

    const Metrics& metrics = m_monitor.metrics();
    switch (m_page) {
    case 2:
        m_card = m_layout->addChild<ListCard>();
        m_card->setLayoutHints({.fillWidth = true});
        for (const auto& battery : metrics.batteries)
            m_card->addRow(battery.name);
        m_built[0] = metrics.batteries.size();
        break;
    case 0:
        addHeading(tr("Logical processors"));
        m_cores = m_layout->addChild<GridLayout>(2);
        m_cores->setColumnSpacing(kTileSpacing);
        m_cores->setRowSpacing(kTileSpacing);
        m_cores->setLayoutHints({.fillWidth = true});
        for (size_t i = 0; i < metrics.cores.size(); ++i)
            m_tiles.push_back(m_cores->addChild<Tile>());
        m_built[0] = metrics.cores.size();
        break;
    case 1:
        m_card = m_layout->addChild<ListCard>();
        m_card->setLayoutHints({.fillWidth = true});
        for (const char* text : {trNoop("In use"), trNoop("Available"), trNoop("Cached"), trNoop("Total memory"), trNoop("Swap")})
            m_card->addRow(tr(text));
        break;
    case 4:
        m_card = m_layout->addChild<ListCard>();
        m_card->setLayoutHints({.fillWidth = true});
        for (const char* text : {trNoop("Download"), trNoop("Upload"), trNoop("Total received"), trNoop("Total sent")})
            m_card->addRow(tr(text));
        addHeading(tr("Network interfaces"));
        for (size_t i = 0; i < metrics.interfaces.size(); ++i) {
            Section section = addSection(m_layout, 4);
            section.rows[0]->setText(tr("State"));
            section.rows[1]->setText(tr("Download"));
            section.rows[2]->setText(tr("Upload"));
            section.rows[3]->setText(tr("Hardware address"));
            m_sections.push_back(section);
        }
        m_built[0] = metrics.interfaces.size();
        break;
    case 3:
        for (size_t i = 0; i < metrics.disks.size(); ++i) {
            Section section = addSection(m_layout, 4);
            section.rows[0]->setText(tr("Device"));
            section.rows[1]->setText(tr("Capacity"));
            section.rows[2]->setText(tr("Read"));
            section.rows[3]->setText(tr("Write"));
            m_sections.push_back(section);
        }
        addHeading(tr("Storage"));
        for (size_t i = 0; i < metrics.volumes.size(); ++i) {
            Section section;
            section.column = m_layout->addChild<ColumnLayout>();
            section.column->setSpacing(8);
            section.column->setLayoutHints({.fillWidth = true});
            section.title = section.column->addChild<SectionLabel>();
            section.title->setLayoutHints({.fillWidth = true});
            section.title->setElide(Label::Elide::Middle);
            section.card = section.column->addChild<ListCard>();
            section.card->setLayoutHints({.fillWidth = true});
            // The usage bar sits 16 below the card's top, inset as the rows' text.
            auto* bar = section.card->addChild<Row>();
            bar->setMargins({16, 16, 16, 0});
            bar->setLayoutHints({.preferredHeight = 22});
            section.usage = bar->addChild<ProgressBar>();
            section.usage->setLayoutHints({.fillWidth = true});
            for (const char* text : {trNoop("Used"), trNoop("Available"), trNoop("File system")})
                section.rows.push_back(section.card->addRow(tr(text)));
            m_volumes.push_back(section);
        }
        m_built[0] = metrics.disks.size();
        m_built[1] = metrics.volumes.size();
        break;
    default:
        if (gpu()) {
            const char* texts[] = {trNoop("Driver"), trNoop("State"), trNoop("Activity"),
                                   trNoop("Video encoder"), trNoop("Video decoder"), trNoop("Temperature"),
                                   trNoop("Clock speed"), trNoop("Memory clock"), trNoop("Video memory"),
                                   trNoop("Power")};
            Section section = addSection(m_layout, std::size(texts));
            for (size_t row = 0; row < std::size(texts); ++row)
                section.rows[row]->setText(tr(texts[row]));
            m_sections.push_back(section);
        }
        m_built[0] = metrics.gpus.size();
        break;
    }
    update();
}

const Gpu* ResourceDetails::gpu() const
{
    const std::vector<Gpu>& gpus = m_monitor.metrics().gpus;
    return m_page >= 5 && size_t(m_page - 5) < gpus.size() ? &gpus[size_t(m_page - 5)] : nullptr;
}

void ResourceDetails::update()
{
    const Metrics& metrics = m_monitor.metrics();
    const bool changed = (m_page == 2 && metrics.batteries.size() != m_built[0])
                         || (m_page == 0 && metrics.cores.size() != m_built[0])
                         || (m_page == 4 && metrics.interfaces.size() != m_built[0])
                         || (m_page == 3 && (metrics.disks.size() != m_built[0] || metrics.volumes.size() != m_built[1]))
                         || (m_page >= 5 && metrics.gpus.size() != m_built[0]);
    if (changed) {
        rebuild();
        return;
    }

    switch (m_page) {
    case 2:
        for (size_t i = 0; i < metrics.batteries.size(); ++i) {
            const auto& battery = metrics.batteries[i];
            auto* row = static_cast<InfoRow*>(m_card->children()[i].get());
            row->setText(battery.name);
            row->setValue(battery.status + (battery.watts ? "  " + Monitor::formatPower(*battery.watts) : ""));
        }
        break;
    case 0:
        for (size_t i = 0; i < m_tiles.size(); ++i) {
            const double usage = metrics.cores[i].usage;
            m_tiles[i]->name->setText(format(tr("CPU {number}"), {{"number", std::to_string(metrics.cores[i].number + 1)}}));
            m_tiles[i]->value->setText(Monitor::formatPercent(usage));
            m_tiles[i]->bar->setVisible(std::isfinite(usage));
            if (std::isfinite(usage))
                m_tiles[i]->bar->setValue(std::clamp(usage / 100, 0.0, 1.0));
            m_tiles[i]->requestLayout();
        }
        break;
    case 1: {
        const auto& rows = m_card->children();
        static_cast<InfoRow*>(rows[0].get())->setValue(Monitor::formatBytes(double(metrics.memory.used)));
        static_cast<InfoRow*>(rows[1].get())->setValue(Monitor::formatBytes(double(metrics.memory.available)));
        static_cast<InfoRow*>(rows[2].get())->setValue(Monitor::formatBytes(double(metrics.memory.cache)));
        static_cast<InfoRow*>(rows[3].get())->setValue(Monitor::formatBytes(double(metrics.memory.total)));
        static_cast<InfoRow*>(rows[4].get())->setValue(
            metrics.memory.swapTotal > 0 ? Monitor::formatBytes(double(metrics.memory.swapUsed)) + " / "
                                               + Monitor::formatBytes(double(metrics.memory.swapTotal))
                                         : tr("Not configured"));
        break;
    }
    case 4: {
        const auto& rows = m_card->children();
        static_cast<InfoRow*>(rows[0].get())->setValue(metrics.networkRatesAvailable ? Monitor::formatRate(metrics.download) : "—");
        static_cast<InfoRow*>(rows[1].get())->setValue(metrics.networkRatesAvailable ? Monitor::formatRate(metrics.upload) : "—");
        static_cast<InfoRow*>(rows[2].get())->setValue(metrics.networkTotalsAvailable ? Monitor::formatBytes(double(metrics.received)) : "—");
        static_cast<InfoRow*>(rows[3].get())->setValue(metrics.networkTotalsAvailable ? Monitor::formatBytes(double(metrics.sent)) : "—");
        for (size_t i = 0; i < m_sections.size(); ++i) {
            const NetworkInterface& adapter = metrics.interfaces[i];
            m_sections[i].title->setText(adapter.name);
            m_sections[i].rows[0]->setValue(adapter.state == "up"     ? tr("Connected")
                                            : adapter.state == "down" ? tr("Disconnected")
                                                                      : tr("Unknown"));
            m_sections[i].rows[1]->setValue(adapter.ratesAvailable ? Monitor::formatRate(adapter.download) : "—");
            m_sections[i].rows[2]->setValue(adapter.ratesAvailable ? Monitor::formatRate(adapter.upload) : "—");
            m_sections[i].rows[3]->setValue(adapter.address.empty() ? "—" : adapter.address);
        }
        break;
    }
    case 3:
        for (size_t i = 0; i < m_sections.size(); ++i) {
            const Disk& disk = metrics.disks[i];
            m_sections[i].title->setText(disk.model.empty() ? disk.name : disk.model);
            m_sections[i].rows[0]->setValue("/dev/" + disk.name);
            m_sections[i].rows[1]->setValue(Monitor::formatBytes(double(disk.size)));
            m_sections[i].rows[2]->setValue(disk.ratesAvailable ? Monitor::formatRate(disk.read) : "—");
            m_sections[i].rows[3]->setValue(disk.ratesAvailable ? Monitor::formatRate(disk.write) : "—");
        }
        for (size_t i = 0; i < m_volumes.size(); ++i) {
            const Volume& volume = metrics.volumes[i];
            m_volumes[i].title->setText(volume.mount);
            m_volumes[i].usage->setValue(volume.total > 0 ? double(volume.used) / double(volume.total) : 0);
            m_volumes[i].rows[0]->setValue(format(tr("{used} of {total}"), {{"used", Monitor::formatBytes(double(volume.used))},
                                                                            {"total", Monitor::formatBytes(double(volume.total))}}));
            m_volumes[i].rows[1]->setValue(Monitor::formatBytes(double(volume.available)));
            m_volumes[i].rows[2]->setValue(volume.type.empty() ? "—" : volume.type);
        }
        break;
    default:
        if (const Gpu* gpu = this->gpu(); gpu && !m_sections.empty()) {
            Section& section = m_sections.front();
            const auto clock = [gpu](double megahertz) {
                return gpu->active ? std::to_string(std::lround(megahertz)) + " MHz" : "—";
            };
            section.title->setText(gpu->name);
            section.rows[0]->setValue(gpu->driver.empty() ? "—" : gpu->driver);
            section.rows[1]->setValue(gpu->active ? tr("Active") : tr("Powered off"));
            section.rows[2]->setValue(gpu->active ? Monitor::formatPercent(gpu->busy) : "—");
            section.rows[2]->setVisible(gpu->hasBusy);
            section.rows[3]->setValue(gpu->active ? Monitor::formatPercent(gpu->encoder) : "—");
            section.rows[3]->setVisible(gpu->hasEncoder);
            section.rows[4]->setValue(gpu->active ? Monitor::formatPercent(gpu->decoder) : "—");
            section.rows[4]->setVisible(gpu->hasDecoder);
            section.rows[5]->setValue(gpu->active && gpu->temperature >= 0 ? Monitor::formatTemperature(gpu->temperature)
                                                                           : "—");
            section.rows[5]->setVisible(gpu->hasTemperature);
            section.rows[6]->setValue(clock(gpu->frequency));
            section.rows[6]->setVisible(gpu->hasFrequency);
            section.rows[7]->setValue(clock(gpu->memoryFrequency));
            section.rows[7]->setVisible(gpu->hasMemoryFrequency);
            section.rows[8]->setValue(gpu->active ? Monitor::formatBytes(double(gpu->vramUsed)) + " / "
                                                        + Monitor::formatBytes(double(gpu->vramTotal))
                                                  : "—");
            section.rows[8]->setVisible(gpu->hasVram);
            section.rows[9]->setValue(gpu->active ? Monitor::formatPower(gpu->power) : "—");
            section.rows[9]->setVisible(gpu->hasPower);
            section.card->updateSeparators();
        }
        break;
    }
}

void ResourceDetails::layout()
{
    if (m_cores) {
        const double width = geometry().width - 24;
        m_cores->setColumns(std::max(1, int(std::floor((width + kTileSpacing) / (kTileWidth + kTileSpacing)))));
    }
    ScrollView::layout();
}
