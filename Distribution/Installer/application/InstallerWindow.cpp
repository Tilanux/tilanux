// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerWindow.h"

#include "views/InstallerFrame.h"
#include "pages/Pages.h"
#include "pages/PartitionPage.h"

#include "base/AppLauncher.h"
#include "base/I18n.h"
#include "base/Logging.h"
#include "base/Paths.h"
#include "base/Settings.h"
#include "ui/Animation.h"
#include "ui/Application.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"
#include "ui/Menu.h"

#include <algorithm>
#include <chrono>
#include <filesystem>

using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace dbus = tilanux::base::dbus;

static const tilanux::base::LogCategory kLog("tilanux.installer");

static constexpr double kSlide = 28;

InstallerWindow::InstallerWindow(Backend& backend)
    : m_backend(backend)
{
    m_window.setTitle(tr("Install Tilanux"));
    m_window.setBackgroundColor(ColorId::SecondBackground);
    m_window.setResizeAroundCenter(true);
    m_window.onWorkAreaChanged = [this] { fitWindow(m_window.size()); };
    m_window.onInteractiveResizeChanged = [this] {
        if (!m_window.isInteractivelyResized())
            m_userSize = m_window.size();
    };
    const tilanux::base::Settings settings(tilanux::base::paths::tilanuxConfig("services"));
    m_reduceMotion = settings.boolValue("Accessibility/reduceMotion");
    m_userSize = {kWindowWidth, kWindowHeight};
    m_window.resize(m_userSize);
    fitWindow(m_window.size());
    m_window.addShortcut(ControlModifier, 'w', [this] { m_window.onCloseRequested(); });
    buildMenu();

    auto root = std::make_unique<InstallerFrame>();
    m_root = root.get();
    m_language = m_root->pages->addChild<LanguagePage>();
    m_account = m_root->pages->addChild<AccountPage>();
    buildPages();
    m_window.setContentView(std::move(root));

    m_root->onContinue = [this] {
        if (m_step != Step::Summary || m_root->primary->hasFocus())
            primaryClicked();
    };
    m_root->primary->onClicked = [this] { primaryClicked(); };
    m_root->back->onClicked = [this] { backClicked(); };
    m_root->other->onClicked = [this] { otherClicked(); };
    m_language->onSelectionChanged = [this] { languageChosen(); };
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });

    m_backend.onStorageChanged = [this] { refreshStorage(); };
    m_backend.onProgress = [this](const std::string& stage, double fraction) {
        m_progress->setDestination(m_backend.destination());
        m_progress->setProgress(stage, fraction, m_backend.uncertain());
        if (m_step != Step::Progress)
            showStep(Step::Progress);
        else
            updateButtons();
    };
    m_backend.onFinished = [this](bool success, const std::string& error) { finished(success, error); };

    // Stopping half way would leave the disk unusable.
    m_window.onCloseRequested = [this] {
        if (m_initial && m_step >= Step::Disk && m_step < Step::Progress)
            returnToUtilities();
        else
            requestQuit();
    };

    m_transition = std::make_unique<Animation>(&m_window);
    m_transition->setDuration(std::chrono::milliseconds(210));
    m_transition->setEasing(Animation::Easing::OutCubic);

    showStep(Step::Language);
}

InstallerWindow::~InstallerWindow()
{
    m_backend.onStorageChanged = {};
    m_backend.onProgress = {};
    m_backend.onFinished = {};
    m_window.setMainMenu(nullptr);
}

void InstallerWindow::fitWindow(SizeF preferred)
{
    const auto area = m_window.availableSize();
    const auto fit = [](double extent, double wanted) {
        return extent > 0 ? std::min(wanted, std::max(1.0, extent - 40)) : wanted;
    };
    const SizeF limit {fit(area.width, preferred.width), fit(area.height, preferred.height)};
    m_window.setMinimumSize({fit(area.width, 520), fit(area.height, 360)});
    if (area.width > 0 && area.height > 0 && m_initial)
        m_window.setMaximumSize({fit(area.width, area.width), fit(area.height, area.height)});
    const auto states = m_window.states();
    if (!states.maximized && !states.fullScreen && !states.tiled && limit != m_window.size())
        m_window.resize(limit);
}

void InstallerWindow::openLive(bool desktop)
{
    m_initial = !desktop;
    if (desktop && !m_backend.isRunning() && m_step != Step::Result) {
        m_window.setMaximumSize({0, 0});
        showStep(Step::Disk);
        loadDisks();
    }
    m_window.onActiveChanged = [this, wasActive = false]() mutable {
        if (m_window.isActive() && wasActive && !m_switching) {
            if (m_backend.isRunning())
                m_backend.reconcile();
            else
                refreshStorage();
        }
        wasActive = true;
    };
}

void InstallerWindow::buildPages()
{
    View* pages = m_root->pages;
    m_utilities = pages->addChild<UtilitiesPage>();
    m_disk = pages->addChild<DiskPage>();
    m_partition = pages->addChild<PartitionPage>(std::filesystem::exists("/sys/firmware/efi"));
    m_partition->setWindow(&m_window);
    m_timeZone = pages->addChild<TimeZonePage>();
    m_summary = pages->addChild<SummaryPage>();
    m_progress = pages->addChild<ProgressPage>();
    m_result = pages->addChild<ResultPage>();

    m_utilities->onActivated = [this] {
        if (m_step == Step::Utilities)
            primaryClicked();
    };
    m_disk->onSelectionChanged = [this] { updateButtons(); };
    m_partition->onChanged = [this] { updateButtons(); };
    m_account->onChanged = [this] { updateButtons(); };
    m_account->onAccepted = [this] { primaryClicked(); };
    m_timeZone->onSelectionChanged = [this] { updateButtons(); };
}

void InstallerWindow::retranslate()
{
    showStep(m_step);
    m_window.setTitle(tr("Install Tilanux"));
    buildMenu();
    m_language->retranslate();

    std::vector<std::unique_ptr<View>> previous;
    const auto action = m_utilities->selection();
    const DiskPage* disk = m_disk;
    const PartitionPage* partition = m_partition;
    const TimeZonePage* timeZone = m_timeZone;
    const ProgressPage* progress = m_progress;
    for (View* page : std::initializer_list<View*> {m_utilities, m_disk, m_partition, m_timeZone, m_summary,
                                                    m_progress, m_result})
        previous.push_back(m_root->pages->takeChild(page));
    buildPages();

    m_utilities->select(action);
    m_disk->takeStateFrom(*disk);
    if (const DiskInfo* chosen = m_disk->selectedDisk(); chosen && m_manual)
        m_partition->setLoading(diskName(*chosen) + " · " + chosen->path + " · " + formatSize(chosen->size));
    m_partition->takeStateFrom(*partition);
    m_account->retranslate();
    m_timeZone->takeStateFrom(*timeZone);
    if (m_step == Step::Summary)
        fillSummary();
    m_progress->takeStateFrom(*progress);
    if (m_step == Step::Result) {
        if (m_succeeded)
            m_result->setSucceeded();
        else
            m_result->setFailed(m_error);
    }
    showStep(m_step);
}

void InstallerWindow::languageChosen()
{
    // tilanux-services switches the whole session, this program included,
    // whose languageChanged then calls retranslate(); quietly, as nothing
    // here needs a restart.
    dbus::Connection* bus = Application::instance()->sessionBus();
    const dbus::Proxy service(bus, "org.tilanux.Services", "/org/tilanux/Services/Language",
                              "org.tilanux.Services.Language");
    const std::vector<std::string> languages {m_language->selectedLanguage().code};
    if (!bus || !service.send("setPreferredLanguagesQuietly", languages))
        CF_WARNING(kLog) << "tilanux-installer: cannot ask the session to change the language";
}

void InstallerWindow::activate()
{
    if (m_window.isHidden())
        m_window.show();
    m_window.activate();
}

Page* InstallerWindow::page(Step step) const
{
    switch (step) {
    case Step::Language:
        return m_language;
    case Step::Utilities:
        return m_utilities;
    case Step::Disk:
        return m_disk;
    case Step::Partition:
        return m_partition;
    case Step::Account:
        return m_account;
    case Step::TimeZone:
        return m_timeZone;
    case Step::Summary:
        return m_summary;
    case Step::Progress:
        return m_progress;
    case Step::Result:
        return m_result;
    }
    return m_language;
}

void InstallerWindow::focusPage()
{
    switch (m_step) {
    case Step::Language:
        m_language->focusList();
        break;
    case Step::Utilities:
        m_utilities->setFocus();
        break;
    case Step::Disk:
        m_disk->setFocus();
        break;
    case Step::Account:
        m_account->focusFirstField();
        break;
    case Step::TimeZone:
        m_timeZone->focusSearch();
        break;
    case Step::Partition:
        m_partition->focusList();
        break;
    case Step::Summary:
        m_root->back->setFocus(FocusReason::Keyboard);
        break;
    case Step::Result:
        m_root->other->setFocus(FocusReason::Keyboard);
        break;
    case Step::Progress:
        break;
    }
}

void InstallerWindow::showStep(Step step)
{
    m_transition->stop();
    m_transition->onUpdate = {};
    m_transition->onFinished = {};
    if (m_step != step) {
        ++m_storageRequest;
        m_retrying = false;
        m_root->resetScroll();
        if (step == Step::Partition || m_step == Step::Partition)
            fitWindow(step == Step::Partition ? SizeF {960, 650} : m_userSize);
    }
    m_step = step;
    for (const auto& child : m_root->pages->children()) {
        const bool active = child.get() == page(step);
        child->setVisible(active);
        child->setEnabled(active);
        child->setOpacity(1);
        child->setTransform({});
    }
    m_root->setHeader(step != Step::Progress && (!m_initial || (step >= Step::Disk && step < Step::Progress)),
                      !m_initial);
    updateButtons();
    focusPage();
}

void InstallerWindow::go(Step step)
{
    if (step == m_step)
        return;
    const double direction = step > m_step ? 1 : -1;
    Page* leaving = page(m_step);
    Page* entering = page(step);
    showStep(step);
    if (!m_reduceMotion) {
        leaving->setVisible(true);
        m_transition->onUpdate = [leaving, entering, direction](double value) {
            leaving->setOpacity(1 - value);
            leaving->setTransform({{-direction * kSlide * value, 0}, 1});
            entering->setOpacity(value);
            entering->setTransform({{direction * kSlide * (1 - value), 0}, 1});
        };
        m_transition->onFinished = [leaving] {
            leaving->setVisible(false);
            leaving->setTransform({});
        };
        m_transition->onUpdate(0);
        m_transition->start();
    }

    if (step == Step::Disk)
        loadDisks();
    if (step == Step::Partition)
        loadLayout();
    if (step == Step::TimeZone)
        m_timeZone->scrollToSelection();
}

void InstallerWindow::updateButtons()
{
    DialogButton* primary = m_root->primary;
    DialogButton* back = m_root->back;
    DialogButton* other = m_root->other;
    primary->setVisible(true);
    primary->setText(tr("Continue"));
    primary->setDestructive(false);
    primary->setEnabled(true);
    back->setVisible(true);
    back->setText(tr("Back"));
    other->setVisible(false);
    other->setEnabled(true);

    switch (m_step) {
    case Step::Language:
        back->setVisible(false);
        break;
    case Step::Utilities:
        break;
    case Step::Disk:
        other->setVisible(true);
        // TRANSLATORS: A button: choose the partitions by hand instead of erasing the disk.
        other->setText(tr("Partition Manually"));
        other->setEnabled(m_disk->selectedDisk());
        primary->setEnabled(m_disk->selectedDisk() && m_disk->selectedDisk()->automatic());
        break;
    case Step::Partition:
        primary->setEnabled(m_partition->isComplete());
        break;
    case Step::Account:
        primary->setEnabled(m_account->isComplete());
        break;
    case Step::TimeZone:
        primary->setEnabled(m_timeZone->selectedZone());
        break;
    case Step::Summary:
        primary->setText(m_manual ? tr("Install") : tr("Erase Disk and Install"));
        primary->setDestructive(m_summary->erases());
        primary->setEnabled(reviewReady());
        break;
    case Step::Progress:
        primary->setVisible(m_backend.uncertain());
        primary->setText(tr("Check Status"));
        back->setVisible(false);
        break;
    case Step::Result:
        back->setVisible(false);
        other->setVisible(true);
        // TRANSLATORS: After a successful installation: go on using the live system instead of restarting.
        other->setText(m_succeeded ? tr("Keep Trying") : m_initial ? tr("Return to Utilities") : tr("Close"));
        primary->setEnabled(!m_retrying && !m_switching);
        primary->setText(m_succeeded ? tr("Restart Now") : tr("Try Again"));
        break;
    }
    m_root->requestLayout();
}

void InstallerWindow::launchDiskUtility()
{
    if (m_launching || m_step != Step::Utilities || m_backend.isRunning() || m_switching)
        return;
    m_launching = true;
    m_utilities->setFocus();
    m_window.requestActivationToken([weak = m_weak.getWeakPtr()](const std::string& token) {
        if (!weak)
            return;
        if (weak->m_step != Step::Utilities || weak->m_switching || weak->m_backend.isRunning()) {
            weak->m_launching = false;
            return;
        }
        Application::instance()->launcher().launchSystem("tilanux-disk-utility", {}, [weak](bool started) {
            if (!weak)
                return;
            weak->m_launching = false;
            if (!started && weak->m_step == Step::Utilities && !weak->m_switching)
                weak->confirm(tr("Disk Utility could not start."), tr("Retry"), [weak] {
                    if (weak)
                        weak->launchDiskUtility();
                });
        }, token);
    });
}

void InstallerWindow::primaryClicked()
{
    if (m_step == Step::Progress && m_backend.uncertain()) {
        m_backend.reconcile();
        return;
    }
    if (m_switching || m_transition->isRunning() || m_backend.isRunning() || (m_alert && m_alert->window()))
        return;
    if (!m_root->primary->isEnabled() || !m_root->primary->isVisible())
        return;
    switch (m_step) {
    case Step::Language:
        go(Step::Utilities);
        break;
    case Step::Utilities:
        switch (m_utilities->selection()) {
        case UtilitiesPage::Action::Install:
            go(Step::Disk);
            break;
        case UtilitiesPage::Action::Try:
            tryDesktop();
            break;
        case UtilitiesPage::Action::DiskUtility:
            launchDiskUtility();
            break;
        }
        break;
    case Step::Disk:
        m_manual = false;
        go(Step::Account);
        break;
    case Step::Partition:
        go(Step::Account);
        break;
    case Step::Account:
        go(Step::TimeZone);
        break;
    case Step::TimeZone:
        if (!reviewReady()) {
            go(Step::Disk);
            break;
        }
        fillSummary();
        go(Step::Summary);
        break;
    case Step::Summary:
        install();
        break;
    case Step::Progress:
        break;
    case Step::Result:
        if (m_succeeded)
            restart();
        else
            retry();
        break;
    }
}

void InstallerWindow::backClicked()
{
    if (m_switching || m_transition->isRunning() || m_backend.isRunning() || (m_alert && m_alert->window()))
        return;
    switch (m_step) {
    case Step::Language:
    case Step::Progress:
    case Step::Result:
        break;
    case Step::Utilities:
        go(Step::Language);
        break;
    case Step::Disk:
        go(Step::Utilities);
        break;
    case Step::Partition:
        go(Step::Disk);
        break;
    case Step::Account:
        go(m_manual ? Step::Partition : Step::Disk);
        break;
    case Step::TimeZone:
        go(Step::Account);
        break;
    case Step::Summary:
        go(Step::TimeZone);
        break;
    }
}

void InstallerWindow::otherClicked()
{
    if (m_switching || m_transition->isRunning() || m_backend.isRunning() || (m_alert && m_alert->window()))
        return;
    switch (m_step) {
    case Step::Result:
        if (!m_succeeded && m_initial)
            go(Step::Utilities);
        else
            tryDesktop();
        break;
    case Step::Disk:
        if (m_disk->selectedDisk()) {
            m_manual = true;
            go(Step::Partition);
        }
        break;
    default:
        break;
    }
}

void InstallerWindow::invalidateDestination()
{
    m_partition->discardDraft();
    m_disk->requireReselection();
    go(Step::Disk);
}

void InstallerWindow::refreshStorage()
{
    if (m_step == Step::Disk) {
        loadDisks();
        return;
    }
    if (m_step < Step::Partition || m_step > Step::Summary || !m_disk->selectedDisk())
        return;
    const auto target = *m_disk->selectedDisk();
    m_backend.loadDisks([this, weak = m_weak.getWeakPtr(), target, request = ++m_storageRequest](
                                std::vector<DiskInfo> disks, std::string error) {
        if (!weak || request != m_storageRequest)
            return;
        if (!error.empty() || std::find(disks.begin(), disks.end(), target) == disks.end())
            invalidateDestination();
        else if (m_step == Step::Partition && m_partition->loading())
            loadLayout();
    });
}

void InstallerWindow::loadDisks()
{
    const auto request = ++m_storageRequest;
    m_disk->setLoading();
    updateButtons();
    m_backend.loadDisks([this, weak = m_weak.getWeakPtr(), request](std::vector<DiskInfo> disks, std::string error) {
        if (!weak || request != m_storageRequest || m_step != Step::Disk)
            return;
        if (!error.empty())
            m_disk->setError(error);
        else {
            const auto& draft = m_partition->plan().layout();
            if (!draft.disk.empty() && std::none_of(disks.begin(), disks.end(), [&draft](const DiskInfo& disk) {
                    return disk.path == draft.disk && disk.snapshot == draft.snapshot;
                }))
                m_partition->discardDraft();
            m_disk->setDisks(std::move(disks));
        }
        updateButtons();
    });
}

bool InstallerWindow::reviewReady() const
{
    const auto* disk = m_disk->selectedDisk();
    const auto* zone = m_timeZone->selectedZone();
    return disk && !disk->path.empty() && zone && !zone->id.empty() && m_account->isComplete()
            && (m_manual ? m_partition->isComplete() && m_partition->plan().layout().disk == disk->path
                                  && m_partition->plan().layout().snapshot == disk->snapshot
                         : disk->automatic());
}

void InstallerWindow::fillSummary()
{
    if (!reviewReady())
        return;
    m_review = {};
    m_account->fillProfile(m_review);
    const auto& target = *m_disk->selectedDisk();
    m_review.disk = target.path;
    m_review.snapshot = target.snapshot;
    m_review.manual = m_manual;
    if (m_manual)
        m_review.partitioning = m_partition->plan().toMap();
    m_review.timeZone = m_timeZone->selectedZone()->id;
    m_review.language = m_language->selectedLanguage().locale;
    m_summary->setSummary(m_review, target, *m_timeZone->selectedZone(), m_manual ? &m_partition->plan() : nullptr);
}

void InstallerWindow::loadLayout()
{
    const DiskInfo* disk = m_disk->selectedDisk();
    if (!disk) {
        go(Step::Disk);
        return;
    }
    // Read again each time: the disk may have changed since.
    m_partition->setLoading(diskName(*disk) + " · " + disk->path + " · " + formatSize(disk->size));
    updateButtons();
    m_backend.loadLayout(disk->path, [this, weak = m_weak.getWeakPtr(), target = *disk, request = ++m_storageRequest](
            installer::DiskLayout layout, std::vector<std::string> fileSystems, std::string error) {
        if (!weak || request != m_storageRequest || m_step != Step::Partition || !m_disk->selectedDisk()
            || *m_disk->selectedDisk() != target)
            return;
        if (!error.empty())
            m_partition->setError(error);
        else if (layout.disk != target.path || layout.snapshot != target.snapshot || layout.size != target.size)
            invalidateDestination();
        else
            m_partition->setLayout(std::move(layout), std::move(fileSystems));
        updateButtons();
    });
}

void InstallerWindow::install()
{
    if (!reviewReady() || m_backend.isRunning())
        return;
    const auto& disk = *m_disk->selectedDisk();
    if (m_review.disk != disk.path || m_review.snapshot != disk.snapshot || m_review.manual != m_manual
        || m_review.manual == m_review.partitioning.empty()) {
        invalidateDestination();
        return;
    }
    auto options = m_review;
    m_account->fillPassword(options);
    m_account->clearPasswords();
    m_backend.install(options);
}

void InstallerWindow::finished(bool success, const std::string& error)
{
    m_account->clearPasswords();
    m_succeeded = success;
    m_error = error;
    if (success)
        m_result->setSucceeded();
    else
        m_result->setFailed(error);
    showStep(Step::Result);
}

void InstallerWindow::retry()
{
    if (m_retrying)
        return;
    if (!m_disk->selectedDisk()) {
        go(Step::Disk);
        return;
    }
    m_retrying = true;
    updateButtons();
    m_backend.loadDisks([this, weak = m_weak.getWeakPtr(), target = *m_disk->selectedDisk(),
                         request = ++m_storageRequest](std::vector<DiskInfo> disks, std::string error) {
        if (!weak || request != m_storageRequest || m_step != Step::Result)
            return;
        m_retrying = false;
        if (!error.empty() || std::find(disks.begin(), disks.end(), target) == disks.end()
            || target.path != m_review.disk || target.snapshot != m_review.snapshot) {
            invalidateDestination();
            return;
        }
        if (m_manual && !m_partition->isComplete())
            go(Step::Partition);
        else if (!m_account->isComplete())
            go(Step::Account);
        else if (!m_timeZone->selectedZone())
            go(Step::TimeZone);
        else {
            fillSummary();
            go(Step::Summary);
        }
    });
}

void InstallerWindow::restart()
{
    m_switching = true;
    updateButtons();
    // QuitAll must leave the result window available to report a refusal.
    m_window.setSkipTaskbar(true);
    m_root->other->setEnabled(false);
    auto complete = [this](const dbus::Reply& reply) {
        if (!reply.isError() && !reply.message().isNull())
            return;
        m_window.setSkipTaskbar(false);
        m_switching = false;
        updateButtons();
        confirm(tr("The computer could not restart."), tr("Retry"), [this] {
            if (m_step == Step::Result && m_succeeded && !m_switching)
                restart();
        });
    };
    auto* bus = Application::instance()->sessionBus();
    if (!bus) {
        complete({});
        return;
    }
    dbus::Proxy session(bus, "org.tilanux.Session", "/Session", "org.tilanux.Session");
    session.setTimeout(std::chrono::minutes(5));
    m_restart = session.callAsync("reboot", complete);
}
