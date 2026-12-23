// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Backend.h"

#include "base/Signal.h"
#include "base/WeakPtr.h"
#include "common/Installer.h"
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
    enum class Step {
        Language,
        Utilities,
        Disk,
        Partition,
        Account,
        TimeZone,
        Summary,
        Progress,
        Result,
    };

    explicit InstallerWindow(Backend& backend);
    ~InstallerWindow();

    tilanux::ui::Window& window() { return m_window; }
    void activate();
    void openLive(bool desktop);
    void requestQuit();
    void tryDesktop();

    // Straight to the step, without the transition.
    void showStep(Step step);
    Step step() const { return m_step; }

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
    bool reviewReady() const;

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
    uint64_t m_storageRequest = 0;
    void loadLayout();
    void install();
    void retry();
    installer::Options m_review;
    tilanux::base::dbus::PendingCall m_restart;
    bool m_retrying = false;
    void finished(bool success, const std::string& error);
    void restart();

    void buildMenu();
    void returnToUtilities();
    void confirm(std::string title, std::string action, std::function<void()> accepted);

    Backend& m_backend;
    tilanux::ui::SizeF m_userSize;
    bool m_reduceMotion = false;
    bool m_initial = true;
    bool m_launching = false;
    bool m_switching = false;
    tilanux::base::dbus::PendingCall m_handoff;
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
    Step m_step = Step::Language;
    // The partitions are chosen by hand instead of erasing the disk.
    bool m_manual = false;
    std::unique_ptr<tilanux::ui::Animation> m_transition;
    bool m_succeeded = false;
    std::string m_error;
    tilanux::base::Subscription m_languageChanged;
    tilanux::base::WeakPtrFactory<InstallerWindow> m_weak {this};
};
