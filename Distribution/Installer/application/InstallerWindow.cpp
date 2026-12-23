// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "InstallerWindow.h"

#include "LanguageConfiguration.h"
#include "views/InstallerFrame.h"
#include "pages/Pages.h"
#include "pages/PartitionPage.h"

#include "base/EventLoop.h"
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

InstallerWindow::InstallerWindow(InstallationClient& client)
    : m_client(client)
    , m_destinations(client)
    , m_liveShell(Application::instance()->sessionBus())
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
    m_window.addShortcut(ControlModifier, 'w', [this] { requestQuit(); });
    m_window.addShortcut(ControlModifier, 'q', [this] { requestQuit(); });
    buildMenu();

    auto root = std::make_unique<InstallerFrame>();
    m_root = root.get();
    m_language = m_root->pages->addChild<LanguagePage>();
    m_account = m_root->pages->addChild<AccountPage>();
    buildPages();
    m_window.setContentView(std::move(root));

    m_root->onContinue = [this] {
        if (m_workflow.step() != Step::Summary || m_root->primary->hasFocus())
            primaryClicked();
    };
    m_root->primary->onClicked = [this] { primaryClicked(); };
    m_root->back->onClicked = [this] { backClicked(); };
    m_root->other->onClicked = [this] { otherClicked(); };
    m_language->onSelectionChanged = [this] { languageChosen(); };
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });

    m_client.onStorageChanged = [this] { refreshStorage(); };
    m_client.onProgress = [this](const std::string& stage, double fraction) {
        m_progress->setDestination(m_client.destination());
        m_progress->setProgress(stage, fraction, m_client.uncertain());
        if (m_workflow.step() != Step::Progress)
            showStep(Step::Progress);
        else
            updateButtons();
    };
    m_client.onFinished = [this](bool success, const std::string& error) { finished(success, error); };

    // Stopping half way would leave the disk unusable.
    m_window.onCloseRequested = [this] { requestQuit(); };
    // Back from a utility or the desktop, the disks may have changed.
    m_window.onActiveChanged = [this, wasActive = false]() mutable {
        if (m_window.isActive() && wasActive && !m_switching) {
            if (m_client.isRunning())
                m_client.reconcile();
            else
                refreshStorage();
        }
        wasActive = true;
    };
    m_liveShell.onTryRequested = [this] { tryDesktop(); };
    m_liveShell.onInstallationRequested = [this](uint32_t generation) { installationRequested(generation); };

    m_transition = std::make_unique<Animation>(&m_window);
    m_transition->setDuration(std::chrono::milliseconds(210));
    m_transition->setEasing(Animation::Easing::OutCubic);

    showStep(Step::Language);
}

InstallerWindow::~InstallerWindow()
{
    m_client.onStorageChanged = {};
    m_client.onProgress = {};
    m_client.onFinished = {};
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
    if (area.width > 0 && area.height > 0)
        m_window.setMaximumSize({fit(area.width, area.width), fit(area.height, area.height)});
    const auto states = m_window.states();
    if (!states.maximized && !states.fullScreen && !states.tiled && limit != m_window.size())
        m_window.resize(limit);
}

void InstallerWindow::requestInstallation()
{
    // Nothing on a window already shown.
    m_window.show();
    // Refused while the desktop is shown: the shell raises the window as it
    // commits the installation presentation.
    m_window.activate();
    m_liveShell.requestInstallation();
}

void InstallerWindow::installationRequested(uint32_t generation)
{
    m_requestedGeneration = generation;
    // A job keeps its progress; the shell shows no desktop while one runs.
    if (!m_client.isRunning() && !m_client.uncertain())
        restoreWorkflow();
    // A window outside the shown presentation receives no frame callbacks,
    // so readiness cannot wait for one. Posted after the render the restore
    // scheduled, the answer follows that frame's commit whenever the window
    // may render. Only the latest generation is answered.
    Application::instance()->loop().post([weak = m_weak.getWeakPtr(), generation] {
        if (weak && weak->m_requestedGeneration == generation)
            weak->m_liveShell.installationPrepared(generation);
    });
}

void InstallerWindow::restoreWorkflow()
{
    // A sheet asked for before the desktop no longer applies.
    m_alert.reset();
    m_destinations.cancel();
    m_account->clearPasswords();
    m_partition->discardDraft();
    m_disk->discardDisks();
    const Step step = m_workflow.restore();
    if (step == Step::Result)
        m_result->setSucceeded();
    m_window.contentView()->setEnabled(true);
    showStep(step);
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
        if (m_workflow.step() == Step::Utilities)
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
    showStep(m_workflow.step());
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
    if (const DiskInfo* chosen = m_disk->selectedDisk(); chosen && m_workflow.manual())
        m_partition->setLoading(diskName(*chosen) + " · " + chosen->path + " · " + formatSize(chosen->size));
    m_partition->takeStateFrom(*partition);
    m_account->retranslate();
    m_timeZone->takeStateFrom(*timeZone);
    if (m_workflow.step() == Step::Summary)
        fillSummary();
    m_progress->takeStateFrom(*progress);
    if (m_workflow.step() == Step::Result) {
        if (m_workflow.succeeded())
            m_result->setSucceeded();
        else
            m_result->setFailed(m_workflow.error());
    }
    showStep(m_workflow.step());
}

void InstallerWindow::languageChosen()
{
    // The session's languageChanged then calls retranslate().
    if (!requestSessionLanguage(Application::instance()->sessionBus(), m_language->selectedLanguage()))
        CF_WARNING(kLog) << "tilanux-installer: cannot ask the session to change the language";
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
    switch (m_workflow.step()) {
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
    if (m_workflow.step() != step) {
        m_destinations.cancel();
        m_retrying = false;
        m_root->resetScroll();
        if (step == Step::Partition || m_workflow.step() == Step::Partition)
            fitWindow(step == Step::Partition ? SizeF {960, 650} : m_userSize);
    }
    m_workflow.setStep(step);
    for (const auto& child : m_root->pages->children()) {
        const bool active = child.get() == page(step);
        child->setVisible(active);
        child->setEnabled(active);
        child->setOpacity(1);
        child->setTransform({});
    }
    m_root->setHeader(InstallationWorkflow::configures(step));
    updateButtons();
    focusPage();
}

void InstallerWindow::go(Step step)
{
    if (step == m_workflow.step())
        return;
    const double direction = step > m_workflow.step() ? 1 : -1;
    Page* leaving = page(m_workflow.step());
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

    switch (m_workflow.step()) {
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
        primary->setText(m_workflow.manual() ? tr("Install") : tr("Erase Disk and Install"));
        primary->setDestructive(m_summary->erases());
        primary->setEnabled(m_workflow.readyForReview(choices()));
        break;
    case Step::Progress:
        primary->setVisible(m_client.uncertain());
        primary->setText(tr("Check Status"));
        back->setVisible(false);
        break;
    case Step::Result:
        back->setVisible(false);
        other->setVisible(true);
        // TRANSLATORS: After a successful installation: go on using the live system instead of restarting.
        other->setText(m_workflow.succeeded() ? tr("Keep Trying") : tr("Return to Utilities"));
        primary->setEnabled(!m_retrying && !m_switching);
        primary->setText(m_workflow.succeeded() ? tr("Restart Now") : tr("Try Again"));
        break;
    }
    m_root->requestLayout();
}

void InstallerWindow::launchDiskUtility()
{
    if (m_launching || m_workflow.step() != Step::Utilities || busy())
        return;
    m_launching = true;
    m_utilities->setFocus();
    // The shell opens it over the installer with a token of its own; an
    // application launched from here would open on the hidden desktop.
    m_liveShell.launchUtility("tilanux-disk-utility", [this](bool started) {
        m_launching = false;
        if (!started && m_workflow.step() == Step::Utilities && !m_switching)
            confirm(tr("Disk Utility could not start."), tr("Retry"), [this] { launchDiskUtility(); });
    });
}

void InstallerWindow::primaryClicked()
{
    if (m_workflow.step() == Step::Progress && m_client.uncertain()) {
        m_client.reconcile();
        return;
    }
    if (m_switching || m_transition->isRunning() || m_client.isRunning() || (m_alert && m_alert->window()))
        return;
    if (!m_root->primary->isEnabled() || !m_root->primary->isVisible())
        return;
    switch (m_workflow.step()) {
    case Step::Language:
    case Step::Partition:
    case Step::Account:
        go(m_workflow.next());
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
        m_workflow.setManual(false);
        go(m_workflow.next());
        break;
    case Step::TimeZone:
        if (!m_workflow.readyForReview(choices())) {
            go(Step::Disk);
            break;
        }
        fillSummary();
        go(m_workflow.next());
        break;
    case Step::Summary:
        install();
        break;
    case Step::Progress:
        break;
    case Step::Result:
        if (m_workflow.succeeded())
            restart();
        else
            retry();
        break;
    }
}

void InstallerWindow::backClicked()
{
    if (m_switching || m_transition->isRunning() || m_client.isRunning() || (m_alert && m_alert->window()))
        return;
    go(m_workflow.previous());
}

void InstallerWindow::otherClicked()
{
    if (m_switching || m_transition->isRunning() || m_client.isRunning() || (m_alert && m_alert->window()))
        return;
    switch (m_workflow.step()) {
    case Step::Result:
        if (m_workflow.succeeded())
            tryDesktop();
        else
            go(Step::Utilities);
        break;
    case Step::Disk:
        if (m_disk->selectedDisk()) {
            m_workflow.setManual(true);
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
    const Step step = m_workflow.step();
    if (step == Step::Disk) {
        loadDisks();
        return;
    }
    if (step < Step::Partition || step > Step::Summary || !m_disk->selectedDisk())
        return;
    m_destinations.listDisks([this, target = *m_disk->selectedDisk()](std::vector<DiskInfo> disks, std::string error) {
        if (!error.empty() || !DestinationDiscovery::offers(disks, target))
            invalidateDestination();
        else if (m_workflow.step() == Step::Partition && m_partition->loading())
            loadLayout();
    });
}

void InstallerWindow::loadDisks()
{
    m_disk->setLoading();
    updateButtons();
    m_destinations.listDisks([this](std::vector<DiskInfo> disks, std::string error) {
        if (m_workflow.step() != Step::Disk)
            return;
        if (!error.empty())
            m_disk->setError(error);
        else {
            if (!DestinationDiscovery::keepsDraft(disks, m_partition->plan().layout()))
                m_partition->discardDraft();
            m_disk->setDisks(std::move(disks));
        }
        updateButtons();
    });
}

InstallationWorkflow::Choices InstallerWindow::choices() const
{
    return {
            .disk = m_disk->selectedDisk(),
            .zone = m_timeZone->selectedZone(),
            .accountComplete = m_account->isComplete(),
            .partitions = &m_partition->plan(),
            .partitionsComplete = m_partition->isComplete(),
    };
}

void InstallerWindow::fillSummary()
{
    const InstallationWorkflow::Choices chosen = choices();
    if (!m_workflow.readyForReview(chosen))
        return;
    installer::Options profile;
    m_account->fillProfile(profile);
    m_workflow.review(std::move(profile), chosen, m_language->selectedLanguage().locale);
    m_summary->setSummary(m_workflow.reviewed(), *chosen.disk, *chosen.zone,
                          m_workflow.manual() ? &m_partition->plan() : nullptr);
}

void InstallerWindow::loadLayout()
{
    const DiskInfo* disk = m_disk->selectedDisk();
    if (!disk) {
        go(Step::Disk);
        return;
    }
    m_partition->setLoading(diskName(*disk) + " · " + disk->path + " · " + formatSize(disk->size));
    updateButtons();
    m_destinations.loadLayout(*disk, [this, target = *disk](installer::DiskLayout layout,
                                                            std::vector<std::string> fileSystems, std::string error) {
        if (m_workflow.step() != Step::Partition || !m_disk->selectedDisk() || *m_disk->selectedDisk() != target)
            return;
        if (!error.empty())
            m_partition->setError(error);
        else if (!DestinationDiscovery::describes(layout, target))
            invalidateDestination();
        else
            m_partition->setLayout(std::move(layout), std::move(fileSystems));
        updateButtons();
    });
}

void InstallerWindow::install()
{
    if (!m_workflow.readyForReview(choices()) || m_client.isRunning())
        return;
    if (!m_workflow.reviewInstallable(*m_disk->selectedDisk())) {
        invalidateDestination();
        return;
    }
    auto options = m_workflow.reviewed();
    m_account->fillPassword(options);
    m_account->clearPasswords();
    m_client.install(options);
}

void InstallerWindow::finished(bool success, const std::string& error)
{
    m_account->clearPasswords();
    m_workflow.finish(success, error);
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
    m_destinations.listDisks([this, target = *m_disk->selectedDisk()](std::vector<DiskInfo> disks, std::string error) {
        if (m_workflow.step() != Step::Result)
            return;
        m_retrying = false;
        if (!error.empty() || !DestinationDiscovery::offers(disks, target) || !m_workflow.reviewedDestination(target)) {
            invalidateDestination();
            return;
        }
        const Step resume = m_workflow.firstIncomplete(choices());
        if (resume == Step::Summary)
            fillSummary();
        go(resume);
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
            if (m_workflow.step() == Step::Result && m_workflow.succeeded() && !m_switching)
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
