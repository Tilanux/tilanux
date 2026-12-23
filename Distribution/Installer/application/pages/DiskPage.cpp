// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Pages.h"

#include "base/I18n.h"
#include "ui/CellLayout.h"
#include "ui/Icon.h"
#include "ui/ListView.h"
#include "ui/ProgressBar.h"
#include "ui/Painter.h"
#include "ui/Theme.h"
#include "ui/Keys.h"

#include <algorithm>
#include <cmath>

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;

static constexpr double kTallRowsShown = 3.5;
static constexpr double kDiskRowHeight = 64;
// As many disks stand side by side; more are a list.
static constexpr size_t kMostTiles = 4;
static constexpr double kTileWidth = 160;
static constexpr double kTileSpacing = 12;
static constexpr double kTileIcon = 72;
// Above a tile's icon and under its text.
static constexpr double kTilePadding = 20;
static constexpr double kTileTextInset = 16;
static constexpr double kTileIconGap = 10;
static constexpr double kTileTextGap = 3;
std::string diskName(const DiskInfo& disk)
{
    return disk.model.empty() ? disk.path : disk.model;
}

const char* diskIcon(const DiskInfo& disk)
{
    return disk.removable ? "drive-harddisk-usb" : "drive-harddisk";
}
// A disk as a plate to choose: its icon over its name and its size.
class DiskPage::Tile : public View
{
public:
    Tile()
    {
        m_icon = addChild<ThemeIcon>(std::string(), kTileIcon);
        m_name = addLabel(this, {}, 13, 500);
        m_detail = addLabel(this, {}, 12);
        for (Label* label : {m_name, m_detail}) {
            label->setTextAlignment(Label::TextAlignment::Center);
            label->setWrap(true);
            label->setMaximumLineCount(label == m_detail ? 4 : 2);
            label->setElide(Label::Elide::Right);
        }
        setTracksHover(true);
    }

    void setDisk(const std::string& icon, std::string name, std::string detail)
    {
        m_icon->setIconName(icon);
        m_name->setText(std::move(name));
        m_detail->setText(std::move(detail));
        requestLayout();
    }

    void setSelected(bool selected)
    {
        if (m_selected == selected)
            return;
        m_selected = selected;
        requestPaint();
    }

    // As tall as its own text needs.
    double preferredHeight() const
    {
        return kTilePadding + kTileIcon + kTileIconGap + m_name->heightForWidth(textWidth()) + kTileTextGap
                + m_detail->heightForWidth(textWidth()) + kTilePadding;
    }

    bool acceptsPointer() const override { return isEnabled(); }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        const double width = geometry().width;
        m_icon->setGeometry({rounding::centeredStart(width, kTileIcon), kTilePadding, kTileIcon, kTileIcon});
        const double nameHeight = m_name->heightForWidth(textWidth());
        double y = kTilePadding + kTileIcon + kTileIconGap;
        m_name->setGeometry({kTileTextInset, y, textWidth(), nameHeight});
        y += nameHeight + kTileTextGap;
        m_detail->setColor(isEnabled() ? Theme::current().disabledText : Theme::current().text);
        m_detail->setGeometry({kTileTextInset, y, textWidth(), m_detail->heightForWidth(textWidth())});
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        const RectF bounds = localRect();
        const Corners corners = themeCorners();
        painter.fillRoundedRect(bounds, kCardRadius, cardColor(), corners);
        if (m_selected) {
            painter.fillRoundedRect(bounds, kCardRadius, theme.highlight.withAlpha(theme.darkMode ? 0.24 : 0.12),
                                    corners);
            painter.strokeRoundedRect(bounds, kCardRadius, theme.highlight, painter.borderWidth(2), corners);
        } else if (isEnabled() && (m_pressed || isHovered())) {
            painter.fillRoundedRect(bounds, kCardRadius, theme.text.withAlpha(m_pressed ? 0.08 : 0.04), corners);
        }
    }

    void hoverChanged() override
    {
        requestPaint();
    }

    void enabledChanged() override
    {
        m_icon->setOpacity(isEnabled() ? 1 : 0.5);
        requestLayout();
    }

    void pointerPress(const PointerEvent&) override
    {
        m_pressed = true;
        requestPaint();
    }

    void pointerRelease(const PointerEvent& event) override
    {
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    static double textWidth() { return kTileWidth - 2 * kTileTextInset; }

    ThemeIcon* m_icon;
    Label* m_name;
    Label* m_detail;
    bool m_selected = false;
    bool m_pressed = false;
};

DiskPage::DiskPage()
{
    setThemeIcon("drive-harddisk");
    setTitle(tr("Choose a Disk"));
    m_row = content()->addChild<View>();
    m_card = content()->addChild<Card>();
    m_list = addChoiceList(m_card, kDiskRowHeight);
    m_list->bindItem = [this](View* item, size_t row) {
        auto* choice = static_cast<ChoiceRow*>(item);
        const DiskInfo& disk = m_disks[row];
        choice->setIconName(diskIcon(disk));
        choice->setTitle(diskName(disk));
        choice->setDetail(detailOf(disk, true));
        choice->setEnabled(isUsable(disk));
        choice->setSelected(int(row) == m_selected);
        choice->setSeparatorVisible(row + 1 < m_disks.size());
        choice->onClicked = [this, row] { select(int(row)); };
    };
    m_busy = content()->addChild<BusyIndicator>();
    m_message = addLabel(content(), {}, 14);
    m_message->setTextAlignment(Label::TextAlignment::Center);
    m_message->setWrap(true);
    setLoading();
}

bool DiskPage::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier)
        return false;
    const bool forward = event.key == key::Right || event.key == key::Down;
    if (!forward && event.key != key::Left && event.key != key::Up)
        return false;
    const int delta = forward ? 1 : -1;
    int index = m_selected < 0 && !forward ? int(m_disks.size()) : m_selected;
    for (index += delta; index >= 0 && size_t(index) < m_disks.size(); index += delta) {
        if (isUsable(m_disks[size_t(index)])) {
            select(index);
            if (!showsTiles())
                m_list->scrollToRow(size_t(index));
            break;
        }
    }
    return true;
}

void DiskPage::takeStateFrom(const DiskPage& other)
{
    m_reselect = other.m_reselect;
    m_previous = other.m_previous;
    if (!other.m_error.empty())
        setError(other.m_error);
    else if (!other.m_loading)
        setDisks(other.m_disks, other.selectedDisk() ? std::optional(*other.selectedDisk()) : std::nullopt);
    m_list->restoreScroll(other.m_list->scrollPosition());
}

void DiskPage::requireReselection()
{
    m_previous.reset();
    m_reselect = true;
    select(-1);
}

void DiskPage::discardDisks()
{
    setLoading();
    m_previous.reset();
    m_reselect = false;
}

void DiskPage::setLoading()
{
    m_error.clear();
    if (selectedDisk())
        m_previous = *selectedDisk();
    m_loading = true;
    m_list->setRowCount(0);
    m_disks.clear();
    select(-1);
    m_message->setText({});
    requestLayout();
}

bool DiskPage::isUsable(const DiskInfo& disk) const
{
    return !disk.snapshot.empty() && disk.size >= installer::kMinimumRootSize;
}

std::string DiskPage::detailOf(const DiskInfo& disk, bool withPath) const
{
    std::string detail = formatSize(disk.size);
    if (withPath)
        detail += " · " + disk.path;
    detail += " · ";
    detail += disk.removable ? tr("Removable") : tr("Internal");
    if (!disk.automatic())
        detail += withPath ? " · " : "\n";
    if (disk.snapshot.empty())
        return detail + tr("Unavailable");
    if (!isUsable(disk))
        return detail + format(tr("Too small, needs {size}"), {{"size", formatSize(installer::kMinimumRootSize)}});
    if (!disk.automatic())
        return detail + format(tr("Automatic needs {size}"), {{"size", formatSize(installer::kMinimumDiskSize)}});
    return detail;
}

static double tilesWidth(size_t count)
{
    return double(count) * (kTileWidth + kTileSpacing) - kTileSpacing;
}

bool DiskPage::showsTiles() const
{
    return !m_tiles.empty() && tilesWidth(m_tiles.size()) <= content()->geometry().width;
}

void DiskPage::setDisks(std::vector<DiskInfo> disks, std::optional<DiskInfo> preferred)
{
    m_error.clear();
    m_loading = false;
    if (!preferred)
        preferred = std::move(m_previous);
    m_previous.reset();
    for (Tile* tile : m_tiles)
        m_row->takeChild(tile);
    m_tiles.clear();
    m_disks = std::move(disks);

    int usable = -1;
    int usableCount = 0;
    int kept = -1;
    for (size_t i = 0; i < m_disks.size(); ++i) {
        const DiskInfo& disk = m_disks[i];
        if (!isUsable(disk))
            continue;
        if (preferred && disk == *preferred)
            kept = int(i);
        if (!disk.removable && disk.automatic()) {
            usable = int(i);
            ++usableCount;
        }
    }
    for (size_t i = 0; m_disks.size() <= kMostTiles && i < m_disks.size(); ++i) {
        const DiskInfo& disk = m_disks[i];
        // Two disks of one name are told apart by their paths.
        const bool shared = std::count_if(m_disks.begin(), m_disks.end(), [&disk](const DiskInfo& other) {
            return diskName(other) == diskName(disk);
        }) > 1;
        Tile* tile = m_row->addChild<Tile>();
        tile->setDisk(diskIcon(disk), diskName(disk), detailOf(disk, shared));
        tile->setEnabled(isUsable(disk));
        tile->onClicked = [this, i] { select(int(i)); };
        m_tiles.push_back(tile);
    }
    m_list->setRowCount(m_disks.size());
    m_message->setText(m_disks.empty() ? tr("No disk was found to install on.") : std::string());
    // One internal disk is the obvious choice.
    if (preferred && kept < 0)
        m_reselect = true;
    select(kept >= 0 ? kept : !m_reselect && usableCount == 1 ? usable : -1);
    requestLayout();
}

void DiskPage::setError(const std::string& error)
{
    setDisks({});
    m_error = error;
    m_message->setText(format(tr("The disks cannot be listed: {error}"), {{"error", error}}));
}

const DiskInfo* DiskPage::selectedDisk() const
{
    return m_selected >= 0 && size_t(m_selected) < m_disks.size() ? &m_disks[size_t(m_selected)] : nullptr;
}

void DiskPage::select(int index)
{
    m_selected = index;
    if (index >= 0)
        m_reselect = false;
    setSubtitle(m_reselect ? tr("The disk changed or was removed. Select a disk again and review your changes.")
                            : tr("Automatic installation erases the selected disk."));
    for (size_t i = 0; i < m_tiles.size(); ++i)
        m_tiles[i]->setSelected(int(i) == index);
    m_list->reload();
    if (onSelectionChanged)
        onSelectionChanged();
}

double DiskPage::tileHeight() const
{
    double height = 0;
    for (const Tile* tile : m_tiles)
        height = std::max(height, tile->preferredHeight());
    return height;
}

double DiskPage::listHeight() const
{
    return std::min(double(m_disks.size()), kTallRowsShown) * kDiskRowHeight;
}

double DiskPage::contentWidth() const
{
    return std::max(540.0, tilesWidth(m_tiles.size()));
}

double DiskPage::contentHeight(double width) const
{
    if (m_loading || m_disks.empty())
        return 64;
    return !m_tiles.empty() && tilesWidth(m_tiles.size()) <= width ? tileHeight() : listHeight();
}

void DiskPage::layoutContent()
{
    const RectF bounds = content()->localRect();
    m_busy->setVisible(m_loading);
    m_busy->setRunning(m_loading);
    m_busy->setGeometry({rounding::centeredStart(bounds.width, 22), rounding::centeredStart(bounds.height, 22), 22, 22});

    m_row->setVisible(!m_loading && showsTiles());
    m_row->setGeometry(bounds);
    const double count = double(m_tiles.size());
    double x = rounding::centeredStart(bounds.width, count * kTileWidth + (count - 1) * kTileSpacing);
    for (Tile* tile : m_tiles) {
        tile->setGeometry({x, 0, kTileWidth, bounds.height});
        x += kTileWidth + kTileSpacing;
    }

    m_card->setVisible(!m_loading && !m_disks.empty() && !showsTiles());
    m_card->setGeometry(bounds);
    m_list->setGeometry(m_card->localRect());

    m_message->setVisible(!m_loading && !m_message->text().empty());
    m_message->setColor(Theme::current().disabledText);
    const double messageHeight = m_message->heightForWidth(bounds.width);
    m_message->setGeometry({0, rounding::centeredStart(bounds.height, messageHeight), bounds.width, messageHeight});
}
