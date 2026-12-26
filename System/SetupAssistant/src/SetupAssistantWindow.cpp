// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "SetupAssistantWindow.h"

#include "WelcomeView.h"
#include "pages/Pages.h"

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/I18n.h"
#include "base/Logging.h"
#include "base/Paths.h"
#include "base/Settings.h"
#include "tilanux/networkmanager/Client.h"
#include "ui/Animation.h"
#include "ui/Application.h"
#include "ui/AssistantFrame.h"
#include "ui/AssistantMetrics.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"

#include <algorithm>
#include <chrono>
#include <initializer_list>

using namespace tilanux::ui;
using tilanux::i18n::tr;
namespace nm = tilanux::networkmanager;

namespace tilanux::setup {

static const base::LogCategory kLog("tilanux.setup-assistant");

static constexpr double kSlide = 28;

SetupAssistantWindow::SetupAssistantWindow(OfferedLanguageCatalog catalog, SetupHints hints, int handoffFd)
    : m_catalog(std::move(catalog))
    , m_hints(std::move(hints))
    , m_firstAccount(base::dbus::Connection::system(), m_progress)
    , m_handoff(Application::instance()->loop(), handoffFd)
    , m_completion(base::dbus::Connection::system())
{
    if (!m_handoff.isAvailable())
        CF_WARNING(kLog) << "tilanux-setup-assistant: started without the Setup shell's handoff channel; "
                            "setup cannot be completed";
    if (!m_catalog.ok())
        CF_WARNING(kLog) << "tilanux-setup-assistant:" << m_catalog.error;
    // Says nothing about the account; the file holds no password.
    if (const std::string error = m_progress.load(); !error.empty())
        CF_WARNING(kLog) << "tilanux-setup-assistant: starting over:" << error;

    m_window.setTitle(tr("Set Up Tilanux"));
    m_window.setBackgroundColor(ColorId::SecondBackground);
    m_window.setResizeAroundCenter(true);
    m_window.onWorkAreaChanged = [this] { fitWindow(m_window.size()); };
    m_window.onInteractiveResizeChanged = [this] {
        if (!m_window.isInteractivelyResized())
            m_userSize = m_window.size();
    };
    // Setup ends by completing, never by closing its window.
    m_window.onCloseRequested = [] {};
    const base::Settings settings(base::paths::tilanuxConfig("services"));
    m_reduceMotion = settings.boolValue("Accessibility/reduceMotion");
    m_userSize = assistantWindowSize(m_window.screenSize().width);
    m_window.resize(m_userSize);
    fitWindow(m_window.size());

    auto root = std::make_unique<AssistantFrame>();
    m_root = root.get();
    View* pages = m_root->pages;
    m_language = pages->addChild<LanguagePage>(m_locale, m_catalog, m_hints);
    m_region = pages->addChild<RegionPage>(m_locale, m_catalog, m_hints);
    m_network = pages->addChild<NetworkPage>(m_networks, m_networkHandler);
    m_account = pages->addChild<AccountPage>(m_hostname, m_firstAccount);
    m_dateTime = pages->addChild<DateTimePage>(m_timeDate, m_zones);
    m_appearancePage = pages->addChild<AppearancePage>(m_appearance, m_firstAccount);
    m_final = pages->addChild<FinalPage>();
    m_window.setContentView(std::move(root));

    for (SetupStep step : kSetupStepOrder)
        page(step)->onChanged = [this] { updateButtons(); };
    if (const OfferedLanguage* language = m_language->selected())
        m_region->setLanguage(*language);
    m_dateTime->setTerritory(m_region->territory());

    m_root->onContinue = [this] { primaryClicked(); };
    m_root->primary->onClicked = [this] { primaryClicked(); };
    m_root->back->onClicked = [this] { backClicked(); };
    m_root->other->onClicked = [this] { otherClicked(); };
    m_languageChanged = Application::instance()->languageChanged.connect([this] { retranslate(); });

    // The network step is shown while a wired or wireless device exists.
    m_networkClientChanged = nm::Client::instance()->changed.connect([this] { updateNetworkDevices(); });
    updateNetworkDevices();

    m_transition = std::make_unique<Animation>(&m_window);
    m_transition->setDuration(std::chrono::milliseconds(210));
    m_transition->setEasing(Animation::Easing::OutCubic);

    resume();
}

SetupAssistantWindow::~SetupAssistantWindow()
{
    m_transition->stop();
    m_transition->onUpdate = {};
    m_transition->onFinished = {};
    m_alert.reset();
    if (m_welcome)
        m_welcome->onFinished = {};
    // Exiting before the handoff: no copy of the password outlives this.
    m_signInPassword.wipe();
    m_firstAccount.wipePassword();
}

void SetupAssistantWindow::activateWindow()
{
    m_window.show();
    m_window.activate();
}

void SetupAssistantWindow::fitWindow(SizeF preferred)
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

void SetupAssistantWindow::updateNetworkDevices()
{
    const nm::Client* client = nm::Client::instance();
    const std::vector<std::string> devices = client->devices();
    const bool present = std::any_of(devices.begin(), devices.end(), [client](const std::string& device) {
        const uint32_t type = client->deviceType(device);
        return type == nm::DeviceEthernet || type == nm::DeviceWifi;
    });
    m_workflow.setNetworkDevices(present ? NetworkDevices::Present : NetworkDevices::Absent);
    updateButtons();
}

SetupPage* SetupAssistantWindow::page(SetupStep step) const
{
    switch (step) {
    case SetupStep::Language:
        return m_language;
    case SetupStep::Region:
        return m_region;
    case SetupStep::Network:
        return m_network;
    case SetupStep::Account:
        return m_account;
    case SetupStep::DateTime:
        return m_dateTime;
    case SetupStep::Appearance:
        return m_appearancePage;
    case SetupStep::Final:
        return m_final;
    }
    return m_language;
}

bool SetupAssistantWindow::busy() const
{
    return m_applying || m_transition->isRunning() || (m_alert && m_alert->window());
}

void SetupAssistantWindow::resume()
{
    if (!m_progress.progress().account) {
        resumeAt(resumeStep(m_progress.progress(), m_workflow));
        return;
    }
    // The recorded account may be gone, which reopens its steps: nothing
    // moves until AccountsService listed the accounts.
    m_applying = true;
    showStep(m_workflow.step());
    m_firstAccount.settle([weak = m_weak.getWeakPtr()](const std::string& error) {
        if (!weak)
            return;
        weak->m_applying = false;
        weak->m_account->showAccount();
        weak->resumeAt(resumeStep(weak->m_progress.progress(), weak->m_workflow));
        // The account step settles again when it continues.
        if (!error.empty())
            weak->showError(error);
    });
}

void SetupAssistantWindow::resumeAt(SetupStep step)
{
    if (!m_workflow.resume(step))
        step = m_workflow.step();
    showStep(step);
}

bool SetupAssistantWindow::record(SetupStep step)
{
    const std::string error = m_progress.record([step](SetupProgress& progress) { progress.complete(step); });
    if (error.empty())
        return true;
    updateButtons();
    showError(error);
    return false;
}

void SetupAssistantWindow::showStep(SetupStep step)
{
    m_transition->stop();
    m_transition->onUpdate = {};
    m_transition->onFinished = {};
    if (m_workflow.step() != step)
        m_root->resetScroll();
    for (const auto& child : m_root->pages->children()) {
        const bool active = child.get() == page(step);
        child->setVisible(active);
        child->setEnabled(active);
        child->setOpacity(1);
        child->setTransform({});
    }
    m_root->setTitle(tr("Set Up Tilanux"));
    m_root->setHeaderVisible(false);
    if (step == SetupStep::Final) {
        m_final->setCompletion(m_handoff.isAvailable(), m_firstAccount.password().empty(),
                               m_firstAccount.userName());
        fillSummary();
    }
    updateButtons();
    if (step != SetupStep::Final)
        page(step)->focusFirst();
    else if (m_final->canContinue())
        m_root->primary->setFocus(FocusReason::Keyboard);
    else if (m_handoff.isAvailable() && m_firstAccount.password().empty())
        m_final->focusFirst();
    else
        m_root->back->setFocus(FocusReason::Keyboard);
}

void SetupAssistantWindow::go(SetupStep step)
{
    const SetupStep from = m_workflow.step();
    if (step == from)
        return;
    const auto index = [](SetupStep s) {
        return std::find(kSetupStepOrder.begin(), kSetupStepOrder.end(), s) - kSetupStepOrder.begin();
    };
    const double direction = index(step) > index(from) ? 1 : -1;
    SetupPage* leaving = page(from);
    SetupPage* entering = page(step);
    showStep(step);
    if (m_reduceMotion)
        return;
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

void SetupAssistantWindow::updateButtons()
{
    if (!m_root)
        return;
    const SetupStep step = m_workflow.step();
    DialogButton* primary = m_root->primary;
    DialogButton* back = m_root->back;
    DialogButton* other = m_root->other;
    // TRANSLATORS: The button on the final step that completes setup and signs the new account in.
    primary->setText(step == SetupStep::Final ? tr("Start Using Tilanux") : tr("Continue"));
    primary->setDestructive(false);
    // Completing setup is not offered when it cannot be carried out.
    primary->setVisible(step != SetupStep::Final || m_handoff.isAvailable());
    primary->setEnabled(!m_applying && page(step)->canContinue());
    back->setText(tr("Back"));
    back->setVisible(m_workflow.previous().has_value());
    back->setEnabled(!m_applying);
    // TRANSLATORS: A button on the network step: go on to the next step without connecting.
    other->setText(tr("Continue Without Network"));
    other->setVisible(step == SetupStep::Network);
    other->setEnabled(!m_applying);
    m_root->requestLayout();
}

void SetupAssistantWindow::primaryClicked()
{
    if (m_completed)
        return;
    const SetupStep step = m_workflow.step();
    SetupPage* current = page(step);
    if (busy() || !m_root->primary->isVisible() || !current->canContinue())
        return;
    if (step == SetupStep::Final) {
        complete();
        return;
    }
    m_applying = true;
    updateButtons();
    // The page may report at once, as a client does for a request it
    // refuses itself, or later from the event loop.
    current->apply([weak = m_weak.getWeakPtr(), step](const std::string& error) {
        if (!weak)
            return;
        weak->m_applying = false;
        if (weak->m_workflow.step() != step) {
            weak->updateButtons();
            return;
        }
        if (!error.empty()) {
            weak->updateButtons();
            // The step stays, with the choice made; trying again applies it
            // again.
            weak->showError(error, [weak] {
                if (weak)
                    weak->primaryClicked();
            });
            return;
        }
        // Applied but not recorded: the step stays, and continuing again
        // applies it again.
        if (!weak->record(step))
            return;
        if (step == SetupStep::Network)
            weak->m_continuedWithoutNetwork = false;
        weak->applied(step);
        const std::optional<SetupStep> next = weak->m_workflow.next();
        if (next && weak->m_workflow.advance(StepOutcome::Applied))
            weak->go(*next);
        else
            weak->updateButtons();
    });
}

void SetupAssistantWindow::backClicked()
{
    if (m_completed || busy())
        return;
    if (const std::optional<SetupStep> previous = m_workflow.previous(); previous && m_workflow.back())
        go(*previous);
}

void SetupAssistantWindow::otherClicked()
{
    if (m_completed || busy() || m_workflow.step() != SetupStep::Network)
        return;
    const std::optional<SetupStep> next = m_workflow.next();
    if (next && record(SetupStep::Network) && m_workflow.advance(StepOutcome::ContinuedWithoutNetwork)) {
        m_continuedWithoutNetwork = true;
        go(*next);
    }
}

void SetupAssistantWindow::applied(SetupStep step)
{
    switch (step) {
    case SetupStep::Language:
        if (const OfferedLanguage* language = m_language->selected()) {
            m_region->setLanguage(*language);
            // The assistant speaks the language from now on; the system
            // locale is already set.
            requestSessionLanguage(language->code);
        }
        break;
    case SetupStep::Region:
        m_dateTime->setTerritory(m_region->territory());
        break;
    default:
        break;
    }
}

void SetupAssistantWindow::showError(const std::string& error, std::function<void()> retry)
{
    alert(tr("The setting could not be applied."), error, std::move(retry));
}

void SetupAssistantWindow::alert(const std::string& title, const std::string& error, std::function<void()> retry)
{
    if (m_alert && m_alert->window())
        return;
    m_alert = std::make_unique<AlertDialog>(&m_window, title, error, AlertDialog::Purpose::Error);
    if (retry) {
        m_alert->setConfirmText(tr("Try Again"));
        m_alert->setCancelText(tr("Cancel"));
        // Run from the loop: the alert is still finishing when it reports,
        // and trying again may show another in its place.
        m_alert->onAccepted = [retry = std::move(retry)] { Application::instance()->loop().post(retry); };
    } else {
        m_alert->setCancelVisible(false);
        m_alert->setConfirmText(tr("OK"));
    }
    m_alert->show();
}

void SetupAssistantWindow::complete()
{
    if (m_completed || busy() || m_workflow.step() != SetupStep::Final || !m_final->canContinue())
        return;
    // Only once every required step reported success (Requirement 13.9);
    // otherwise the first one that did not is shown.
    if (const std::optional<SetupStep> blocking = stepBlockingCompletion(m_progress.progress(), m_workflow)) {
        resumeAt(*blocking);
        alert(tr("Setup cannot finish yet."), tr("Complete this step first."), {});
        return;
    }
    if (!m_firstAccount.exists()) {
        resumeAt(SetupStep::Account);
        alert(tr("Setup cannot finish yet."), tr("The account setup created cannot be found. Create it again."), {});
        return;
    }
    if (!m_handoff.isAvailable())
        return;
    m_applying = true;
    updateButtons();
    m_completion.request([weak = m_weak.getWeakPtr()](const std::string& error) {
        if (!weak)
            return;
        weak->m_applying = false;
        if (!error.empty()) {
            // Setup stays pending; the final step stays, and trying again
            // asks the display manager again.
            weak->updateButtons();
            weak->alert(tr("Setup could not be completed."), error, [weak] {
                if (weak)
                    weak->complete();
            });
            return;
        }
        weak->completed();
    });
}

void SetupAssistantWindow::completed()
{
    // The display manager removed the setup state: setup never starts again,
    // and nothing here configures anything more. The steps go; only the
    // password the handoff needs is kept, out of its field.
    m_completed = true;
    if (m_final->canContinue() && m_firstAccount.password().empty())
        m_signInPassword = m_final->takePassword();
    m_languageChanged = {};
    m_networkClientChanged = {};
    m_transition->stop();
    m_transition->onUpdate = {};
    m_transition->onFinished = {};
    m_alert.reset();
    m_root = nullptr;
    m_language = nullptr;
    m_region = nullptr;
    m_network = nullptr;
    m_account = nullptr;
    m_dateTime = nullptr;
    m_appearancePage = nullptr;
    m_final = nullptr;
    auto welcome = std::make_unique<WelcomeView>(&m_window, m_reduceMotion);
    m_welcome = welcome.get();
    m_window.setContentView(std::move(welcome));
    // The welcome waits for nothing and reports nothing (Requirement 13.11);
    // the handoff follows it.
    m_welcome->onFinished = [this] { handOff(); };
    m_welcome->start();
}

void SetupAssistantWindow::handOff()
{
    const PasswordBuffer& password = m_firstAccount.password().empty() ? m_signInPassword : m_firstAccount.password();
    const bool sent = !password.empty()
            && m_handoff.request(m_firstAccount.userName(), password.view(),
                                 [weak = m_weak.getWeakPtr()](bool sessionStarted, const std::string& description) {
                                     if (weak)
                                         weak->handoffEnded(sessionStarted, description);
                                 });
    // Sent once, or not at all: no copy is kept either way.
    m_signInPassword.wipe();
    m_firstAccount.wipePassword();
    if (!sent) {
        // The shell never received the request, so it starts the assistant
        // again, which asks for the password to sign in with.
        CF_CRITICAL(kLog) << "tilanux-setup-assistant: cannot ask the Setup shell for the session handoff";
        Application::instance()->quit(1);
    }
}

void SetupAssistantWindow::handoffEnded(bool sessionStarted, const std::string& description)
{
    if (sessionStarted) {
        CF_INFO(kLog) << "tilanux-setup-assistant: the account's session was started";
        Application::instance()->quit(0);
        return;
    }
    // The display manager shows the login screen in the setup session's
    // place; the shell does not start the assistant again.
    CF_WARNING(kLog) << "tilanux-setup-assistant: the session handoff failed:" << description;
    Application::instance()->quit(1);
}

void SetupAssistantWindow::requestSessionLanguage(const std::string& code)
{
    base::dbus::Connection* bus = Application::instance()->sessionBus();
    if (!bus) {
        CF_WARNING(kLog) << "tilanux-setup-assistant: no session bus to change the language on";
        return;
    }
    const base::dbus::Proxy service(bus, "org.tilanux.Services", "/org/tilanux/Services/Language",
                                    "org.tilanux.Services.Language");
    const std::vector<std::string> languages {code};
    if (!service.send("setPreferredLanguagesQuietly", languages))
        CF_WARNING(kLog) << "tilanux-setup-assistant: cannot ask the session to change the language";
}

void SetupAssistantWindow::fillSummary()
{
    FinalPage::Summary summary;
    if (const OfferedLanguage* language = m_language->selected())
        summary.language = language->name;
    summary.region = m_region->regionName();
    summary.keyboard = m_region->layoutName();
    if (!m_continuedWithoutNetwork)
        summary.network = m_network->connectionName();
    const std::string fullName = m_account->fullName();
    summary.account = fullName.empty() ? m_account->userName() : fullName + " (" + m_account->userName() + ")";
    summary.computer = m_account->computerName();
    summary.timeZone = m_dateTime->zoneName();
    summary.appearance = m_appearancePage->dark() ? tr("Dark") : tr("Light");
    m_final->setSummary(summary);
}

void SetupAssistantWindow::retranslate()
{
    if (m_completed)
        return;
    m_window.setTitle(tr("Set Up Tilanux"));
    for (SetupStep step : kSetupStepOrder)
        page(step)->retranslate();
    showStep(m_workflow.step());
}

} // namespace tilanux::setup
