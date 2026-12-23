// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DestinationDiscovery.h"
#include "InstallationClient.h"
#include "InstallationWorkflow.h"
#include "LiveShellClient.h"

#include "base/Signal.h"
#include "base/WeakPtr.h"
#include "contracts/InstallationRequest.h"
#include "ui/Window.h"

#include <memory>

namespace tilanux::ui {
class Animation;
class AlertDialog;
class Menu;
}

class Page;
class LanguagePage;
class UtilitiesPage;
class DiskPage;
class PartitionPage;
class AccountPage;
class TimeZonePage;
class SummaryPage;
class ProgressPage;
class ResultPage;

class InstallerFrame;

class InstallerWindow
{
public:
    using Step = InstallationWorkflow::Step;

    explicit InstallerWindow(InstallationClient& client);
    ~InstallerWindow();

    tilanux::ui::Window& window() { return m_window; }
    // Every way of starting or activating the installer ends here: the
    // window is shown and the live shell asked for the installation
    // presentation.
    void requestInstallation();
    // The live shell prepares the installation presentation for `generation`:
    // the workflow is restored, and the shell told once the window drew it.
    void installationRequested(uint32_t generation);
    // Quit and close: ignored during a job or a transition; from a configured
    // step, back to the chooser once confirmed; otherwise Try Tilanux offered.
    void requestQuit();
    // Confirmed first when configured choices would be left.
    void tryDesktop();

    // Straight to the step, without the transition.
    void showStep(Step step);
    Step step() const { return m_workflow.step(); }

    LanguagePage* languagePage() const { return m_language; }
    UtilitiesPage* utilitiesPage() const { return m_utilities; }
    DiskPage* diskPage() const { return m_disk; }
    PartitionPage* partitionPage() const { return m_partition; }
    AccountPage* accountPage() const { return m_account; }
    TimeZonePage* timeZonePage() const { return m_timeZone; }
    SummaryPage* summaryPage() const { return m_summary; }
    ProgressPage* progressPage() const { return m_progress; }
    ResultPage* resultPage() const { return m_result; }

private:
    void fitWindow(tilanux::ui::SizeF preferred);
    void focusPage();
    void launchDiskUtility();
    // A job runs or may run, the step shows its progress, or the
    // presentation is changing.
    bool busy() const;
    void handOff();
    // Credentials, plan and devices discarded; the chooser or result shown.
    void restoreWorkflow();
    InstallationWorkflow::Choices choices() const;

    Page* page(Step step) const;
    // The language list and account fields live across translation changes.
    void buildPages();
    // The pages made again in the language now spoken, with what was chosen
    // and typed on them.
    void retranslate();
    void go(Step step);
    void updateButtons();
    void primaryClicked();
    void backClicked();
    void otherClicked();
    void languageChosen();
    void fillSummary();
    void refreshStorage();
    void invalidateDestination();
    void loadDisks();
    void loadLayout();
    void install();
    void retry();
    tilanux::base::dbus::PendingCall m_restart;
    bool m_retrying = false;
    void finished(bool success, const std::string& error);
    void restart();

    void buildMenu();
    void returnToUtilities();
    void confirm(std::string title, std::string action, std::function<void()> accepted);

    InstallationClient& m_client;
    DestinationDiscovery m_destinations;
    InstallationWorkflow m_workflow;
    tilanux::ui::SizeF m_userSize;
    bool m_reduceMotion = false;
    bool m_launching = false;
    bool m_switching = false;
    // The latest generation the live shell asked to be prepared.
    uint32_t m_requestedGeneration = 0;
    std::unique_ptr<tilanux::ui::Menu> m_mainMenu;
    tilanux::ui::Window m_window;
    std::unique_ptr<tilanux::ui::AlertDialog> m_alert;
    InstallerFrame* m_root = nullptr;
    LanguagePage* m_language = nullptr;
    UtilitiesPage* m_utilities = nullptr;
    DiskPage* m_disk = nullptr;
    PartitionPage* m_partition = nullptr;
    AccountPage* m_account = nullptr;
    TimeZonePage* m_timeZone = nullptr;
    SummaryPage* m_summary = nullptr;
    ProgressPage* m_progress = nullptr;
    ResultPage* m_result = nullptr;
    std::unique_ptr<tilanux::ui::Animation> m_transition;
    tilanux::base::Subscription m_languageChanged;
    // Destroyed before the pages its answers reach.
    LiveShellClient m_liveShell;
    tilanux::base::WeakPtrFactory<InstallerWindow> m_weak {this};
};
