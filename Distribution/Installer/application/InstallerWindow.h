// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "DestinationDiscovery.h"
#include "InstallationClient.h"
#include "InstallationWorkflow.h"

#include "base/AppLauncher.h"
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
    // Shows and raises the installer window; a second launch of the installer
    // routes here to bring the running one forward.
    void activateWindow();
    // Quit and close: ignored during a job or a transition; from a configured
    // step, back to the chooser once confirmed; otherwise nothing, since the
    // installer is the whole installation session.
    void requestQuit();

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
    // A job runs or may run, the step shows its progress, or a restart is
    // under way.
    bool busy() const;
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
    // A restart is being carried out: the result window stays while it runs.
    bool m_switching = false;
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
    // Launches installation utilities through the session runtime; the
    // Installation shell stacks them over the installer window.
    tilanux::base::ApplicationLauncher m_launcher;
    tilanux::base::WeakPtrFactory<InstallerWindow> m_weak {this};
};
