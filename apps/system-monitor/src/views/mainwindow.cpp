// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "mainwindow.h"

#include "components.h"
#include "monitor.h"
#include "processdetails.h"
#include "resourcedetails.h"
#include "historygraph.h"

#include "base/i18n.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "ui/clipboard.h"
#include "ui/dialog_window.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/scroll_view.h"
#include "ui/theme.h"
#include "ui/toast.h"
#include "ui/window_header.h"

#include <algorithm>
#include <array>
#include <optional>

using namespace tilanux::resources;

using namespace tilanux::ui;
using tilanux::i18n::format;
using tilanux::i18n::tr;
using tilanux::i18n::trn;
using tilanux::i18n::trNoop;

static const char* const kPageTitles[] = {trNoop("CPU"), trNoop("Memory"), trNoop("Energy"),
                                          trNoop("Disk"), trNoop("Network")};

// Several GPUs are told apart by number, in the order they are listed.
static std::string gpuTitle(size_t index, size_t count)
{
    if (count <= 1)
        return tr("GPU");
    // TRANSLATORS: one of several GPUs in the View menu, such as "GPU 2".
    return format(tr("GPU {number}"), {{"number", std::to_string(index + 1)}});
}

class MainWindow::Root : public View
{
public:
    explicit Root(MainWindow* owner)
    {
        processes = addChild<ProcessesPage>(owner->m_monitor, owner->m_selection);
        processes->onResourceChanged = [owner](int page) { owner->setCurrentPage(page); };
        graph = addChild<HistoryGraph>();
        graph->setName("historyGraph");
        details = addChild<ResourceDetails>(owner->m_monitor, 0);
        for (auto& line : lines) {
            line = addLabel(this, {}, 9);
            line->setElide(Label::Elide::Right);
        }
        lines.front()->setName("pageTitle");
        lines.front()->setWeight(600);
    }

    ProcessesPage* processes;
    ResourceDetails* details;
    HistoryGraph* graph;
    std::array<Label*, 5> lines;

protected:
    void layout() override
    {
        const double width = geometry().width;
        const double top = std::max(0.0, geometry().height - 130);
        processes->setGeometry({0, 0, width, top});
        const double split = std::clamp(width * 0.29, 230.0, 360.0);
        for (size_t i = 0; i < lines.size(); ++i)
            lines[i]->setGeometry({16, top + 10 + i * 22, split - 26, 20});
        graph->setGeometry({split, top + 16, width - 2 * split - 16, 98});
        details->setGeometry({width - split, top + 8, split - 4, 114});
    }
};

MainWindow::MainWindow(Monitor& monitor)
    : m_monitor(monitor)
    , m_toast(&m_window)
{
    m_window.resize({907, 600});
    m_window.setMinimumSize({840, 600});
    m_window.setRestoresSize("Main");
    buildContent();

    m_window.addShortcut(ControlModifier, 'f', [this] {
        m_processes->focusSearch();
    });
    m_window.addShortcut(ControlModifier, key::letter('q'), [] { Application::instance()->quit(); });
    m_window.addShortcut(NoModifier, key::Escape, [this] {
        if (m_processes->isEditingSearch() || !m_monitor.processes().search().empty())
            m_processes->clearSearch();
        else if (m_page >= 5)
            setCurrentPage(0);
    });

    m_updated = m_monitor.updated.connect([this] { update(); });
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });
    setCurrentPage(0);
    buildMainMenu();
}

void MainWindow::buildContent()
{
    m_window.setTitle(tr("Activity Monitor"));
    auto root = std::make_unique<Root>(this);
    m_root = root.get();
    m_processes = m_root->processes;
    m_window.setContentView(std::move(root));

    m_contextMenu.clear();
    m_contextMenu.addItem(tr("Details"), [this] { openDetails(); });
    m_contextMenu.addItem(tr("Copy Process ID"), [this] { Clipboard::setText(std::to_string(m_selection.pid)); });
    m_contextMenu.addSeparator();
    m_contextMenu.addItem(tr("Quit"), [this] { confirmEnd(false); });
    m_contextMenu.addItem(tr("Force Quit"), [this] { confirmEnd(true); });

    m_processes->onOpenDetails = [this] { openDetails(); };
    m_processes->onConfirmEnd = [this](bool force) { confirmEnd(force); };
    m_processes->onContextMenu = [this](PointF position) {
        updateContextMenu();
        m_contextMenu.popup(&m_window, position);
    };
}

void MainWindow::buildMainMenu()
{
    m_window.setMainMenu(nullptr);
    m_mainMenu = std::make_unique<Menu>();

    Menu* application = m_mainMenu->addSubmenu(tr("Activity Monitor"));
    application->setRole(MenuRole::Application);
    application->addItem(tr("About Activity Monitor"), [this] { openAbout(); });
    application->addSeparator();
    application->addItem(tr("Hide Activity Monitor"), [this] { m_window.hideApplication(); });
    application->addSeparator();
    const size_t quit = application->addItem(tr("Quit Activity Monitor"), [] { Application::instance()->quit(); });
    application->setItemKeyEquivalent(quit, "q", ControlModifier);

    Menu* edit = m_mainMenu->addSubmenu(tr("Edit"));
    const size_t find = edit->addItem(tr("Find"), [this] {
        m_processes->focusSearch();
    });
    edit->setItemKeyEquivalent(find, "f", ControlModifier);

    Menu* view = m_mainMenu->addSubmenu(tr("View"));
    fillViewMenu(view);
    // The GPUs may have changed since.
    view->onAboutToShow = [this, view] { fillViewMenu(view); };

    Menu* windowMenu = m_mainMenu->addSubmenu(tr("Window"));
    windowMenu->setRole(MenuRole::Windows);
    windowMenu->addItem(tr("Minimize"), [this] { m_window.minimize(); });
    windowMenu->addItem(tr("Zoom"), [this] { m_window.setMaximized(!m_window.states().maximized); });

    m_window.setMainMenu(m_mainMenu.get());
}

void MainWindow::fillViewMenu(Menu* view)
{
    view->clear();
    for (int page = 0; page < pageCount(); ++page) {
        const size_t item = view->addItem(pageTitle(page), [this, page] { setCurrentPage(page); });
        view->setItemChecked(item, page == m_page);
    }
    view->setItemEnabled(5, !m_monitor.metrics().gpus.empty());
    view->addSeparator();
    int scope = 0;
    for (auto name : {tr("Applications"), tr("My Processes"), tr("All Processes")}) {
        const auto item = view->addItem(name, [this, scope] { m_monitor.setScope(scope); });
        view->setItemChecked(item, scope == m_monitor.scope());
        ++scope;
    }
    view->addSeparator();
    static constexpr int kIntervals[] = {1000, 2000, 5000};
    const size_t firstInterval = view->addItem(tr("Update Every Second"), [this] { m_monitor.setInterval(kIntervals[0]); });
    view->addItem(tr("Update Every 2 Seconds"), [this] { m_monitor.setInterval(kIntervals[1]); });
    view->addItem(tr("Update Every 5 Seconds"), [this] { m_monitor.setInterval(kIntervals[2]); });
    for (size_t i = 0; i < 3; ++i)
        view->setItemChecked(firstInterval + i, m_monitor.interval() == kIntervals[i]);
}

int MainWindow::pageCount() const
{
    return 5 + int(std::max<size_t>(1, m_monitor.metrics().gpus.size()));
}

std::string MainWindow::pageTitle(int page) const
{
    if (page < 5)
        return tr(kPageTitles[page]);
    return gpuTitle(size_t(page - 5), m_monitor.metrics().gpus.size());
}

void MainWindow::openAbout()
{
    if (!m_about) {
        m_about = std::make_unique<AboutDialog>(&m_window);
        m_about->setName(tr("Activity Monitor"));
        m_about->setDescription(tr("Shows what your computer is doing."));
        m_about->setIconSource("utilities-system-monitor");
    }
    m_about->show();
}

// The views are made again; the page, the scope, the search, the selection
// and an open details window stay.
void MainWindow::retranslate()
{
    const int page = m_page;
    std::optional<Selection> details;
    if (m_details)
        details = m_details->target();
    m_details.reset();
    m_confirm.reset();
    const bool about = m_about && m_about->isShown();
    m_about.reset();
    buildContent();
    buildMainMenu();
    setCurrentPage(page);
    if (about)
        openAbout();
    m_processes->selectionChanged();
    if (details) {
        m_details = std::make_unique<ProcessDetails>(&m_window, m_monitor, *details);
        m_details->onClosed = [this] { m_details.reset(); };
        m_details->show();
    }
}

MainWindow::~MainWindow() = default;

void MainWindow::setCurrentPage(int page)
{
    page = std::clamp(page, 0, pageCount() - 1);
    m_page = page;
    m_processes->setResource(page);
    update();
}

void MainWindow::activate()
{
    m_window.show();
    m_window.activate();
}

const ProcessRecord* MainWindow::selectedProcess() const
{
    return m_selection.application ? m_monitor.application(m_selection.pid, m_selection.startTicks)
                                   : m_monitor.process(m_selection.pid, m_selection.startTicks);
}

void MainWindow::openDetails()
{
    if (!selectedProcess())
        return;
    m_details = std::make_unique<ProcessDetails>(&m_window, m_monitor, m_selection);
    m_details->onClosed = [this] { m_details.reset(); };
    m_details->show();
}

void MainWindow::confirmEnd(bool force)
{
    const ProcessRecord* process = selectedProcess();
    if (!process || !Monitor::canManage(*process))
        return;
    const bool application = m_selection.application;
    const std::string name = process->displayName;
    const std::string title = format(force ? tr("Force quit {name}?") : tr("Quit {name}?"), {{"name", name}});
    const char* text = application ? (force ? tr("All of its processes will stop immediately. Unsaved work may be lost.")
                                            : tr("The application will be asked to quit. Unsaved work may be lost."))
                                   : (force ? tr("The process will stop immediately. Unsaved work may be lost.")
                                            : tr("The process will be asked to quit. Unsaved work may be lost."));
    m_confirm = std::make_unique<ConfirmDialog>(&m_window, title, text);
    m_confirm->setConfirmText(force ? tr("Force Quit") : tr("Quit"));
    m_confirm->setDestructive(true);
    m_confirm->onAccepted = [this, target = m_selection, force] {
        const std::string error = target.application ? m_monitor.endApplication(target.pid, target.startTicks, force)
                                                     : m_monitor.endProcess(target.pid, target.startTicks, force);
        if (!error.empty())
            m_toast.show(error);
    };
    m_confirm->show();
}

void MainWindow::updateContextMenu()
{
    const ProcessRecord* process = selectedProcess();
    const bool manage = process && Monitor::canManage(*process);
    m_contextMenu.setItemEnabled(0, process != nullptr);
    m_contextMenu.setItemEnabled(3, manage);
    m_contextMenu.setItemEnabled(4, manage);
}

void MainWindow::update()
{
    const Metrics& metrics = m_monitor.metrics();
    const History& history = m_monitor.history();
    const bool ready = m_monitor.ready();
    const int64_t duration = int64_t(m_monitor.historyDuration()) * 1000;
    if (m_page >= pageCount()) {
        setCurrentPage(0);
        return;
    }
    const auto bytes = [](uint64_t n) { return Monitor::formatBytes(double(n)); };
    const auto percent = [](double value) { return Monitor::formatPercent(value); };
    const auto diskRate = [&metrics](double rate) {
        return metrics.diskRatesAvailable ? Monitor::formatRate(rate) : "—";
    };
    auto* graph = m_root->graph;
    graph->setColor(Theme::current().highlight);
    graph->setSecondaryColor(accent::orange);
    graph->setGridColor(Theme::current().text.withAlpha(0.10));
    graph->setDuration(duration);
    graph->setTimestamps(history.timestamps);
    graph->setMaximum(m_page == 3 || m_page == 4 ? 0 : 100);
    graph->setSecondaryValues({});
    graph->setVisible(ready && m_page != 2);
    std::array<std::string, 5> lines{pageTitle(m_page)};
    switch (m_page) {
    case 0:
        lines[1] = tr("System") + std::string("  ") + percent(metrics.systemPercent);
        lines[2] = tr("User") + std::string("  ") + percent(metrics.userPercent);
        lines[3] = tr("Idle and I/O wait") + std::string("  ") + percent(100 - metrics.cpuPercent);
        lines[4] = trn("{n} process", "{n} processes", metrics.processCount) + std::string(" · ")
                   + trn("{n} thread", "{n} threads", metrics.threadCount);
        graph->setValues(history.cpuPercent);
        break;
    case 1:
        lines[1] = tr("In use") + std::string("  ") + bytes(metrics.memory.used);
        lines[2] = tr("Available") + std::string("  ") + bytes(metrics.memory.available);
        lines[3] = tr("Total memory") + std::string("  ") + bytes(metrics.memory.total);
        lines[4] = tr("Stall (10 s)") + std::string("  ")
                   + (metrics.memory.stallPercent ? percent(*metrics.memory.stallPercent) : "—");
        graph->setValues(history.memoryPercent);
        break;
    case 2:
        lines[1] = metrics.batteries.empty() ? tr("No battery data") : tr("Battery power");
        lines[2] = tr("Per-process power unavailable");
        break;
    case 3:
        lines[1] = tr("Read") + std::string("  ") + diskRate(metrics.diskRead);
        lines[2] = tr("Write") + std::string("  ") + diskRate(metrics.diskWrite);
        lines[3] = tr("Physical disks") + std::string("  ") + std::to_string(metrics.disks.size());
        graph->setValues(history.diskRead);
        graph->setSecondaryValues(history.diskWrite);
        break;
    case 4:
        lines[1] = tr("Received") + std::string("  ") + (metrics.networkTotalsAvailable ? bytes(metrics.received) : "—");
        lines[2] = tr("Sent") + std::string("  ") + (metrics.networkTotalsAvailable ? bytes(metrics.sent) : "—");
        if (metrics.networkRatesAvailable)
            lines[3] = "↓ " + Monitor::formatRate(metrics.download) + "  ↑ " + Monitor::formatRate(metrics.upload);
        lines[4] = tr("Per-process traffic unavailable");
        graph->setValues(history.download);
        graph->setSecondaryValues(history.upload);
        break;
    default: {
        const auto index = size_t(m_page - 5);
        if (index >= metrics.gpus.size() || index >= history.gpus.size()) {
            lines[1] = tr("No GPU data");
            graph->setVisible(false);
            break;
        }
        const auto& gpu = metrics.gpus[index];
        lines[1] = gpu.name;
        if (gpu.active && gpu.hasBusy)
            lines[2] = percent(gpu.busy);
        if (gpu.active && gpu.hasTemperature)
            lines[3] = Monitor::formatTemperature(gpu.temperature);
        if (gpu.active && gpu.hasPower)
            lines[4] = Monitor::formatPower(gpu.power);
        graph->setVisible(gpu.active && (gpu.hasBusy || gpu.hasTemperature));
        graph->setValues(gpu.hasBusy ? history.gpus[index].percent : history.gpus[index].temperature);
        break;
    }
    }
    m_root->details->setVisible(ready);
    if (!ready || !m_monitor.error().empty())
        lines = {pageTitle(m_page), m_monitor.error().empty() ? tr("Collecting data…") : m_monitor.error()};
    for (size_t i = 0; i < lines.size(); ++i) {
        m_root->lines[i]->setText(lines[i]);
        m_root->lines[i]->setToolTip(lines[i]);
    }
    m_root->details->setPage(m_page);
    m_root->requestLayout();
}
