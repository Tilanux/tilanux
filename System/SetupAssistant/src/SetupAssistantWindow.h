// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <string>

#include "FirstAccount.h"
#include "OfferedLanguages.h"
#include "PasswordBuffer.h"
#include "SessionHandoffClient.h"
#include "SetupCompletion.h"
#include "SetupProgress.h"
#include "SetupState.h"
#include "SetupWorkflow.h"
#include "base/Signal.h"
#include "base/WeakPtr.h"
#include "tilanux/appearance/Appearance.h"
#include "tilanux/hostname/Hostname.h"
#include "tilanux/locale/Locale.h"
#include "tilanux/networkmanager/Handler.h"
#include "tilanux/networkmanager/NetworkModel.h"
#include "tilanux/timedate/TimeDate.h"
#include "tilanux/timedate/TimeZoneCatalog.h"
#include "ui/Window.h"

namespace tilanux::ui {
class AlertDialog;
class Animation;
class AssistantFrame;
}

namespace tilanux::setup {

class SetupPage;
class LanguagePage;
class RegionPage;
class NetworkPage;
class AccountPage;
class DateTimePage;
class AppearancePage;
class FinalPage;
class WelcomeView;

// The Setup Assistant's one window: the step pages on the shared assistant
// frame, Continue applying the step's choice through its system service and
// moving on only once the service reported success and the step was
// recorded in Setup_Progress, Back returning through the steps shown. It
// starts at the first step not recorded complete. The window cannot be
// closed: setup ends by completing.
//
// A step whose service reports a failure stays, shows the service's error
// and offers to try again (Requirement 13.8). From the final step, once
// every required step reported success (13.9), the window asks the display
// manager to complete setup; once it did, the welcome runs on its own
// (13.10, 13.11), and after it the window asks the Setup shell for the
// Session_Handoff of the account (16.5). The password is wiped as soon as
// the request is sent, and on exit (16.7). Whatever the handoff's outcome,
// the assistant then exits: the display manager puts the account's session,
// or after a failure the login screen, in the setup session's place (16.6).
class SetupAssistantWindow
{
public:
    // `catalog` and `hints` are read once by the caller: the offered
    // languages, and the installer's preselection from the setup session's
    // environment. `handoffFd` is the assistant's end of the Setup shell's
    // handoff channel, taken over; -1 without one, when setup cannot be
    // completed.
    SetupAssistantWindow(OfferedLanguageCatalog catalog, SetupHints hints, int handoffFd);
    ~SetupAssistantWindow();

    SetupAssistantWindow(const SetupAssistantWindow&) = delete;
    SetupAssistantWindow& operator=(const SetupAssistantWindow&) = delete;

    ui::Window& window() { return m_window; }
    void activateWindow();
    SetupStep step() const { return m_workflow.step(); }
    // The account setup created and the password set for it, for the
    // handoff.
    FirstAccount& firstAccount() { return m_firstAccount; }

private:
    SetupPage* page(SetupStep step) const;
    void fitWindow(ui::SizeF preferred);
    void updateNetworkDevices();
    void showStep(SetupStep step);
    // Where a restarted assistant goes on: once the recorded account is
    // settled, the first step not recorded complete.
    void resume();
    void resumeAt(SetupStep step);
    // Records `step` complete; shows the error and returns false when that
    // cannot be written.
    bool record(SetupStep step);
    void go(SetupStep step);
    void updateButtons();
    void primaryClicked();
    void backClicked();
    void otherClicked();
    // After a step's choice was applied: what later steps take from it.
    void applied(SetupStep step);
    // Shows `error` over the window. With `retry`, the alert offers to try
    // again, which runs it.
    void showError(const std::string& error, std::function<void()> retry = {});
    void alert(const std::string& title, const std::string& error, std::function<void()> retry);
    // From the final step: completion, then the welcome, then the handoff.
    void complete();
    void completed();
    void handOff();
    void handoffEnded(bool sessionStarted, const std::string& description);
    void requestSessionLanguage(const std::string& code);
    void fillSummary();
    void retranslate();
    bool busy() const;

    const OfferedLanguageCatalog m_catalog;
    const SetupHints m_hints;

    // The system configuration clients the pages apply their steps through.
    // They outlive the pages, which hold references to them; each cancels
    // its pending calls when it goes.
    locale::Locale m_locale;
    hostname::Hostname m_hostname;
    timedate::TimeDate m_timeDate;
    const timedate::TimeZoneCatalog m_zones;
    appearance::Appearance m_appearance;
    networkmanager::NetworkModel m_networks;
    networkmanager::Handler m_networkHandler;
    // What setup completed, and the account it created; the pages hold
    // references to the account, so both outlive them.
    SetupProgressStore m_progress;
    FirstAccount m_firstAccount;

    SetupWorkflow m_workflow;
    // The Setup shell's handoff channel and the display manager's
    // CompleteSetup; each cancels what it has in flight when it goes.
    SessionHandoffClient m_handoff;
    DisplayManagerCompletion m_completion;
    // The password a restarted assistant asked for on the final step, for
    // the handoff only; wiped once the request is sent, and on exit.
    PasswordBuffer m_signInPassword;
    // The display manager completed setup: the steps are gone and nothing
    // more is configured.
    bool m_completed = false;
    // A step's choice is being applied; nothing moves until it reports.
    bool m_applying = false;
    bool m_continuedWithoutNetwork = false;
    bool m_reduceMotion = false;
    ui::SizeF m_userSize;

    ui::Window m_window;
    ui::AssistantFrame* m_root = nullptr;
    LanguagePage* m_language = nullptr;
    RegionPage* m_region = nullptr;
    NetworkPage* m_network = nullptr;
    AccountPage* m_account = nullptr;
    DateTimePage* m_dateTime = nullptr;
    AppearancePage* m_appearancePage = nullptr;
    FinalPage* m_final = nullptr;
    WelcomeView* m_welcome = nullptr;
    std::unique_ptr<ui::AlertDialog> m_alert;
    std::unique_ptr<ui::Animation> m_transition;
    base::Subscription m_languageChanged;
    base::Subscription m_networkClientChanged;
    base::WeakPtrFactory<SetupAssistantWindow> m_weak {this};
};

} // namespace tilanux::setup
