// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "processespage.h"

#include "ui/button.h"
#include "ui/window_header.h"
#include <unistd.h>
#include <cstdio>
#include "components.h"
#include "monitor.h"
#include "processlist.h"

#include "base/i18n.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/painter.h"
#include "ui/search_field.h"
#include "ui/segmented_control.h"
#include "ui/text_field.h"
#include "ui/theme.h"
#include "ui/window.h"

#include <algorithm>
#include <array>

using namespace tilanux::resources;

using namespace tilanux::ui;
using tilanux::i18n::tr;
using tilanux::i18n::trNoop;

static constexpr double kMargin = 8;
static constexpr double kRowHeight = 24;
static constexpr double kFieldHeight = 28;
static constexpr double kHeaderHeight = 25;
static constexpr double kToolbarHeight = 50;

struct TableColumn
{
    ProcessColumn key;
    const char* title;
    double width;
};

using Key = ProcessColumn;
using Columns = std::array<TableColumn, 6>;

static const Columns& columns(int resource)
{
    static constexpr TableColumn name{Key::Name, trNoop("Process Name"), 0};
    static constexpr TableColumn pid{Key::Pid, trNoop("PID"), 68};
    static constexpr TableColumn user{Key::User, trNoop("User"), 112};
    static constexpr TableColumn threads{Key::Threads, trNoop("Threads"), 80};
    static constexpr TableColumn cpu{Key::Cpu, trNoop("% CPU"), 78};
    static constexpr TableColumn time{Key::CpuTime, trNoop("CPU Time"), 100};
    static constexpr TableColumn rss{Key::Rss, trNoop("RSS"), 98};
    static constexpr Columns processor{{name, cpu, time, threads, user, pid}};
    static constexpr Columns memory{{name, rss, {Key::Pss, trNoop("PSS"), 98}, threads, user, pid}};
    static constexpr Columns disk{{name, {Key::BytesRead, trNoop("Bytes Read"), 104},
                                  {Key::BytesWritten, trNoop("Bytes Written"), 112},
                                  {Key::Read, trNoop("Read/s"), 100}, {Key::Write, trNoop("Write/s"), 100}, pid}};
    static constexpr Columns context{{name, cpu, rss, threads, user, pid}};
    switch (resource) {
    case 0: return processor;
    case 1: return memory;
    case 3: return disk;
    default: return context;
    }
}

static std::string cell(const ProcessRecord& p, ProcessColumn key)
{
    switch (key) {
    case Key::Cpu: return p.cpuAvailable ? Monitor::formatPercent(p.cpu) : "—";
    case Key::CpuTime: {
        static const long ticks = sysconf(_SC_CLK_TCK);
        if (ticks <= 0)
            return "—";
        const auto seconds = p.cpuTicks / ticks;
        char time[48];
        std::snprintf(time, sizeof(time), "%llu:%02u:%02u", static_cast<unsigned long long>(seconds / 3600),
                      unsigned(seconds / 60 % 60), unsigned(seconds % 60));
        return time;
    }
    case Key::Threads: return std::to_string(p.threads);
    case Key::User: return p.user;
    case Key::Pid: return std::to_string(p.pid);
    case Key::Rss: return Monitor::formatBytes(double(p.rss));
    case Key::Pss: return p.pssAvailable ? Monitor::formatBytes(double(p.pss)) : "—";
    case Key::Read: return p.ratesAvailable ? Monitor::formatRate(p.readRate) : "—";
    case Key::Write: return p.ratesAvailable ? Monitor::formatRate(p.writeRate) : "—";
    case Key::BytesRead: return p.ioAvailable ? Monitor::formatBytes(double(p.readBytes)) : "—";
    case Key::BytesWritten: return p.ioAvailable ? Monitor::formatBytes(double(p.writeBytes)) : "—";
    case Key::Name: return p.displayName;
    }
    return {};
}

bool ProcessListView::keyPress(const KeyEvent& event)
{
    if (event.modifiers != NoModifier)
        return ListView::keyPress(event);
    if (event.key == key::Up || event.key == key::Down) {
        if (onStep)
            onStep(event.key == key::Up ? -1 : 1);
        return true;
    }
    // Qt's Keys.onReturnPressed: the keypad's Enter is another key.
    if (event.key == key::Return) {
        if (onOpen)
            onOpen();
        return true;
    }
    if (event.key == key::Delete) {
        if (onQuit)
            onQuit();
        return true;
    }
    return ListView::keyPress(event);
}

// A round button with the quit glyph; disabled, it sinks into the page.
class ProcessesPage::QuitButton : public View
{
public:
    QuitButton()
        : m_icon(addChild<Icon>("quit", 16))
    {
        m_icon->setName("endProcessIcon");
    }

    bool acceptsPointer() const override { return true; }

    std::function<void()> onClicked;

protected:
    void layout() override
    {
        m_icon->setGeometry({rounding::centeredStart(geometry().width, 16), rounding::centeredStart(geometry().height, 16), 16, 16});
        m_icon->setColor(Theme::current().text);
        m_icon->setOpacity(isEnabled() ? 1.0 : 0.35);
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        Color fill = theme.secondBackground;
        if (!isEnabled())
            fill = theme.text.withAlpha(0.04);
        else if (m_pressed)
            fill = tint(theme.secondBackground, theme.text.withAlpha(0.06));
        else if (m_hovered)
            fill = tint(theme.secondBackground, theme.text.withAlpha(0.025));
        painter.fillRoundedRect(localRect(), Theme::current().bigRadius, fill);
    }

    void pointerEnter() override
    {
        m_hovered = true;
        requestPaint();
    }

    void pointerLeave() override
    {
        m_hovered = false;
        requestPaint();
    }

    void pointerPress(const PointerEvent& event) override
    {
        if (event.button != MouseButton::Left)
            return;
        m_pressed = true;
        requestPaint();
    }

    void pointerRelease(const PointerEvent& event) override
    {
        if (!m_pressed)
            return;
        m_pressed = false;
        requestPaint();
        if (localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    Icon* m_icon;
    bool m_hovered = false;
    bool m_pressed = false;
};

// A column's title, which sorts the list by the column.
class ProcessesPage::ColumnHeader : public View
{
public:
    ColumnHeader(std::string column, std::string title, bool numeric)
        : m_column(std::move(column))
        , m_numeric(numeric)
        , m_label(addLabel(this, std::move(title), 9, 500))
        , m_indicator(addChild<Icon>("chevron-down", 10))
    {
    }

    const std::string& column() const { return m_column; }

    void setIndicator(bool visible, bool ascending)
    {
        m_indicator->setVisible(visible);
        m_indicator->setIconName(ascending ? "chevron-up" : "chevron-down");
    }

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }

    std::function<void()> onClicked;

protected:
    void paint(Painter& painter) override
    {
        if (hasVisibleFocus())
            painter.fillRoundedRect(localRect(), 4, Theme::current().highlight.withAlpha(0.18));
    }

    bool keyPress(const KeyEvent& event) override
    {
        if (event.modifiers != NoModifier || event.key != key::Space)
            return false;
        m_spacePressed = true;
        return true;
    }

    bool keyRelease(const KeyEvent& event) override
    {
        if (event.key != key::Space || !m_spacePressed)
            return false;
        m_spacePressed = false;
        if (onClicked)
            onClicked();
        return true;
    }

    void layout() override
    {
        const Color color = Theme::current().disabledText;
        const SizeF size = m_label->sizeHint();
        const double width = std::min(size.width, std::max(0.0, geometry().width - 16));
        const double x = m_numeric ? geometry().width - width - 14 : 12;
        m_label->setColor(color);
        m_label->setGeometry({x, rounding::centeredStart(geometry().height, size.height), width, size.height});
        // Numeric titles stay flush with their values; the indicator sits in the cell's 12 px margin.
        m_indicator->setColor(color);
        m_indicator->setGeometry({x + width + 2, rounding::centeredStart(geometry().height, 10), 10, 10});
    }

    void pointerPress(const PointerEvent& event) override { m_pressed = event.button == MouseButton::Left; }

    void pointerRelease(const PointerEvent& event) override
    {
        const bool pressed = m_pressed;
        m_pressed = false;
        if (pressed && localRect().contains(event.position) && onClicked)
            onClicked();
    }

private:
    std::string m_column;
    bool m_numeric;
    Label* m_label;
    Icon* m_indicator;
    bool m_pressed = false;
    bool m_spacePressed = false;
};

// One process or application of the list.
class ProcessesPage::Row : public View
{
public:
    explicit Row(ProcessesPage* page)
        : m_page(page)
        , m_icon(addChild<ThemeIcon>("application-x-executable", 16))
        , m_name(addLabel(this, {}, 9))
    {
        m_name->setVerticallyCentered(true);
        for (size_t i = 0; i < m_values.size(); ++i) {
            m_values[i] = addLabel(this, {}, 9);
            m_values[i]->setVerticallyCentered(true);
            m_values[i]->setTextAlignment(Label::TextAlignment::Right);
        }
    }

    void bind(size_t row, const ProcessRecord& process, bool highlighted)
    {
        m_row = row;
        m_highlighted = highlighted;
        m_icon->setIconName(process.iconName.empty() ? "application-x-executable" : process.iconName);
        m_name->setText(process.displayName);
        const auto& fields = columns(m_page->m_resource);
        for (size_t i = 0; i < m_values.size(); ++i)
            m_values[i]->setText(cell(process, fields[i + 1].key));
        requestLayout();
        requestPaint();
    }

    bool acceptsPointer() const override { return true; }

protected:
    void layout() override
    {
        const Theme& theme = Theme::current();
        const double height = geometry().height;
        const double nameWidth = m_page->nameWidth();
        m_width = m_page->m_table->geometry().width;
        m_icon->setGeometry({12, rounding::centeredStart(height, 16), 16, 16});
        m_name->setColor(m_highlighted ? theme.highlightedText : theme.text);
        m_name->setGeometry({34, 0, std::max(0.0, nameWidth - 34 - 12), height});
        double x = nameWidth;
        for (size_t i = 0; i < m_values.size(); ++i) {
            const double width = columns(m_page->m_resource)[i + 1].width;
            const Color normal = i >= 2 ? theme.disabledText : theme.text;
            m_values[i]->setColor(m_highlighted ? theme.highlightedText : normal);
            m_values[i]->setGeometry({x, 0, width - 12, height});
            x += width;
        }
    }

    void paint(Painter& painter) override
    {
        const Theme& theme = Theme::current();
        const RectF rect{0, 0, m_width, geometry().height};
        if (m_highlighted)
            painter.fillRect(rect, theme.highlight);
        else if (m_row % 2)
            painter.fillRect(rect, theme.text.withAlpha(0.04));
    }

    void pointerPress(const PointerEvent& event) override
    {
        // The list reaches past the table to the window's edge for its scroll bar.
        if (event.position.x >= m_width)
            return;
        if (event.button == MouseButton::Right) {
            m_page->select(m_row);
            if (m_page->onContextMenu)
                m_page->onContextMenu(mapToWindow(event.position));
            return;
        }
        if (event.button != MouseButton::Left)
            return;
        m_page->select(m_row);
        m_page->m_list->setFocus(FocusReason::Mouse);
        if (event.clickCount == 2 && m_page->onOpenDetails)
            m_page->onOpenDetails();
    }

private:
    ProcessesPage* m_page;
    size_t m_row = 0;
    bool m_highlighted = false;
    double m_width = 0;
    ThemeIcon* m_icon;
    Label* m_name;
    std::array<Label*, 5> m_values{};
};

// A hairline the width of the table, one device pixel at any scale.
class Hairline : public View
{
protected:
    void paint(Painter& painter) override
    {
        painter.drawHorizontalLine(0, 0, geometry().width, Theme::current().text.withAlpha(0.07), 1);
    }
};

ProcessesPage::ProcessesPage(Monitor& monitor, Selection& selection)
    : m_monitor(monitor)
    , m_selection(selection)
    , m_header(addChild<WindowHeader>(kToolbarHeight))
    , m_title(addLabel(this, tr("Activity Monitor"), 10, 600))
    , m_subtitle(addLabel(this, {}, 8))
    , m_inspect(addChild<Button>(tr("Info")))
    , m_resources(addChild<SegmentedControl>(std::vector<std::string>{
          tr("CPU"), tr("Memory"), tr("Energy"), tr("Disk"), tr("Network")}))
    , m_search(addChild<SearchField>(tr("Search")))
    , m_quit(addChild<QuitButton>())
    , m_table(addChild<Plate>(0))
    , m_hairline(m_table->addChild<Hairline>())
    , m_list(addChild<ProcessListView>())
    , m_empty(m_table->addChild<Column>())
{
    m_header->setButtonsCentered(true);
    m_title->setName("monitorTitle");
    m_subtitle->setName("processScope");
    m_resources->setName("resources");
    m_inspect->setName("inspectProcess");
    m_inspect->onClicked = [this] {
        if (onOpenDetails)
            onOpenDetails();
    };
    m_search->setName("processSearch");
    m_quit->setName("endProcessButton");
    m_table->setName("processTable");
    m_list->setName("processList");
    m_list->setClickFocusOnly(false);
    m_resources->setFontSize(12);
    m_resources->setContentHeight(kFieldHeight - 4);
    m_resources->onCurrentChanged = [this](int index) {
        if (onResourceChanged)
            onResourceChanged(index);
    };
    m_subscriptions.push_back(m_monitor.scopeChanged.connect([this] {
        clearSelection();
        reload();
    }));

    m_search->setFontSize(points(9));
    m_search->setText(m_monitor.processes().search());
    m_search->onTextChanged = [this] {
        m_monitor.processes().setSearch(m_search->text());
        m_monitor.applications().setSearch(m_search->text());
        clearSelection();
    };

    m_quit->onClicked = [this] {
        if (onConfirmEnd)
            onConfirmEnd(false);
    };

    m_table->setClipsChildren(true);
    m_list->setRowHeight(kRowHeight);
    m_list->createItem = [this] { return std::make_unique<Row>(this); };
    m_list->bindItem = [this](View* item, size_t row) {
        const ProcessRecord* process = list().at(row);
        if (!process)
            return;
        const bool highlighted = m_selection.pid == process->pid && m_selection.startTicks == process->startTicks
                                 && m_selection.application == applicationsMode();
        static_cast<Row*>(item)->bind(row, *process, highlighted);
    };
    m_list->onStep = [this](int step) {
        const int count = int(list().count());
        if (count == 0)
            return;
        const int current = list().indexOf(m_selection.pid);
        const int row = std::clamp(current + step, 0, count - 1);
        select(size_t(row));
        m_list->scrollToRow(size_t(row));
    };
    m_list->onOpen = [this] {
        if (onOpenDetails)
            onOpenDetails();
    };
    m_list->onQuit = [this] {
        if (onConfirmEnd)
            onConfirmEnd(false);
    };

    auto* empty = static_cast<Column*>(m_empty);
    empty->setSpacing(8);
    m_emptyTitle = addLabel(empty, {}, 0, 500);
    m_emptyTitle->setTextAlignment(Label::TextAlignment::Center);
    m_emptyTitle->setLayoutHints({.fillWidth = true});
    m_emptyText = addLabel(empty, {}, 9);
    m_emptyText->setTextAlignment(Label::TextAlignment::Center);
    m_emptyText->setLayoutHints({.fillWidth = true});

    for (ProcessList* processes : {&m_monitor.processes(), &m_monitor.applications()}) {
        m_subscriptions.push_back(processes->changed.connect([this, processes] {
            if (processes == &list())
                reload();
        }));
        m_subscriptions.push_back(processes->sortingChanged.connect([this] { updateSorting(); }));
    }
    m_subscriptions.push_back(m_monitor.updated.connect([this] { reload(); }));
    setResource(0);
}

void ProcessesPage::setResource(int index)
{
    if (index == m_resource)
        return;
    if ((index >= 5) != (m_resource >= 5)) {
        std::vector<std::string> items{tr("CPU"), tr("Memory"), tr("Energy"), tr("Disk"), tr("Network")};
        if (index >= 5)
            items.push_back(tr("GPU"));
        m_resources->setItems(std::move(items));
    }
    m_resource = index;
    m_resources->setCurrentIndex(std::min(index, 5));
    for (auto* header : m_headers)
        m_table->takeChild(header);
    m_headers.clear();
    const auto& fields = columns(index);
    bool sorted = false;
    for (const auto& field : fields) {
        const std::string key(columnKey(field.key));
        auto* header = m_table->addChild<ColumnHeader>(key, tr(field.title), field.width > 0);
        header->setName(key);
        header->onClicked = [this, key] { m_monitor.sortBy(key); };
        m_headers.push_back(header);
        sorted |= key == list().sortColumn();
    }
    if (!sorted)
        m_monitor.sortBy(std::string(columnKey(fields[1].key)));
    updateSorting();
    reload();
}

bool ProcessesPage::applicationsMode() const
{
    return m_monitor.scope() == 0;
}

ProcessList& ProcessesPage::list() const
{
    return applicationsMode() ? m_monitor.applications() : m_monitor.processes();
}

bool ProcessesPage::isEditingSearch() const
{
    return m_search->hasFocus();
}

void ProcessesPage::focusSearch()
{
    m_search->setFocus(FocusReason::Other);
    m_search->selectAll();
}

void ProcessesPage::clearSearch()
{
    m_search->setText({});
    m_monitor.processes().setSearch({});
    m_monitor.applications().setSearch({});
    clearSelection();
    m_list->setFocus(FocusReason::Other);
}

void ProcessesPage::selectionChanged()
{
    const ProcessRecord* process = m_selection.application ? m_monitor.application(m_selection.pid, m_selection.startTicks)
                                                           : m_monitor.process(m_selection.pid, m_selection.startTicks);
    m_inspect->setEnabled(process != nullptr);
    m_quit->setEnabled(process && Monitor::canManage(*process));
    m_list->reload();
}

void ProcessesPage::select(size_t row)
{
    const ProcessRecord* process = list().at(row);
    m_selection.application = applicationsMode();
    m_selection.pid = process ? process->pid : 0;
    m_selection.startTicks = process ? process->startTicks : 0;
    selectionChanged();
    if (onSelectionChanged)
        onSelectionChanged();
}

void ProcessesPage::clearSelection()
{
    m_selection.pid = 0;
    m_selection.startTicks = 0;
    m_selection.application = applicationsMode();
    selectionChanged();
    if (onSelectionChanged)
        onSelectionChanged();
}

void ProcessesPage::reload()
{
    const char* scopes[] = {trNoop("Applications"), trNoop("My Processes"), trNoop("All Processes")};
    m_subtitle->setText(tr(scopes[m_monitor.scope()]));
    const size_t count = list().count();
    m_list->setRowCount(count);
    m_empty->setVisible(count == 0 && m_monitor.ready());
    m_emptyTitle->setText(applicationsMode() ? tr("No applications found") : tr("No processes found"));
    m_emptyText->setText(tr("Try a different name, user, or process ID."));
    selectionChanged();
    requestLayout();
}

void ProcessesPage::updateSorting()
{
    const ProcessList& processes = m_monitor.processes();
    for (ColumnHeader* header : m_headers)
        header->setIndicator(header->column() == processes.sortColumn(), processes.ascending());
}

double ProcessesPage::nameWidth() const
{
    double width = m_table->geometry().width;
    for (const auto& column : columns(m_resource))
        width -= column.width;
    return std::max(0.0, width);
}

void ProcessesPage::layout()
{
    const double width = geometry().width;
    const double height = geometry().height;
    const double right = width - kMargin;
    m_header->setGeometry({0, 0, width, kToolbarHeight});
    m_title->setGeometry({82, 7, 144, 19});
    m_subtitle->setColor(Theme::current().disabledText);
    m_subtitle->setGeometry({82, 26, 144, 17});
    const double y = (kToolbarHeight - kFieldHeight) / 2;
    m_quit->setGeometry({230, y, kFieldHeight, kFieldHeight});
    m_inspect->setGeometry({264, y, 54, kFieldHeight});
    const double searchWidth = std::clamp(width * 0.18, 136.0, 248.0);
    const double searchX = right - searchWidth;
    m_search->setGeometry({searchX, y, searchWidth, kFieldHeight});
    const double track = std::clamp(searchX - 342, 0.0, 440.0);
    m_resources->setGeometry({330 + (searchX - 342 - track) / 2, y, track, kFieldHeight});

    const double tableTop = kToolbarHeight;
    m_table->setGeometry({kMargin, tableTop, width - 2 * kMargin, std::max(0.0, height - tableTop)});
    const double tableWidth = m_table->geometry().width;
    double x = 0;
    for (size_t i = 0; i < m_headers.size(); ++i) {
        const double columnWidth = i ? columns(m_resource)[i].width : nameWidth();
        m_headers[i]->setGeometry({x, 0, columnWidth, kHeaderHeight});
        x += columnWidth;
    }
    const Window* window = this->window();
    const double hairline = 1 / (window ? window->scale() : 1.0);
    m_hairline->setGeometry({0, kHeaderHeight, tableWidth, hairline});
    // Its scroll bar lives at the window's right edge, beside the table rather than over its rows.
    const double listTop = kHeaderHeight + hairline;
    m_list->setGeometry({kMargin, tableTop + listTop, width - kMargin,
                         std::max(0.0, m_table->geometry().height - listTop)});
    m_emptyText->setColor(Theme::current().disabledText);
    const double emptyWidth = std::max(0.0, tableWidth - 64);
    const double emptyHeight = m_empty->heightForWidth(emptyWidth);
    m_empty->setGeometry({rounding::centeredStart(tableWidth, emptyWidth), rounding::centeredStart(m_table->geometry().height, emptyHeight),
                          emptyWidth, emptyHeight});
}
