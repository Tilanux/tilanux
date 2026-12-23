// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Installation/InstallationPresentation.h"

#include <chrono>

#include "base/EventLoop.h"
#include "base/I18n.h"
#include "runtime/MainLoop.h"
#include "scene/WindowAnimation.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Installation/InstallerConnection.h"
#include "platform/EmbeddedWindow.h"
#include "ui/ColorProvider.h"
#include "ui/DialogWindow.h"
#include "ui/Keys.h"
#include "ui/Label.h"
#include "wm/Activation.h"
#include "wm/UtilityStack.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

namespace tilanux::shell {

using namespace std::chrono_literals;
using i18n::tr;

namespace {

constexpr char kTerminal[] = "tilanux-terminal";
constexpr char kDiskUtility[] = "tilanux-disk-utility";

} // namespace

InstallationPresentation::InstallationPresentation(Shell &shell, Services services)
    : m_shell(shell)
    , m_installer(services.installer)
    , m_tryDesktop(std::move(services.tryDesktop))
{
    m_hadOwner = m_installer.hasOwner();
    m_subscriptions.push_back(m_installer.changed.connect([this] { installerChanged(); }));
    m_retryDeadline.setSingleShot(true);
    m_retryDeadline.onTimeout = [this] {
        if (!m_installer.window())
            showRecovery(false);
    };
}

InstallationPresentation::~InstallationPresentation()
{
    m_weak.invalidateWeakPtrs();
    m_subscriptions.clear();
    m_retryDeadline.stop();
    if (wm::WindowManager *manager = m_shell.windowManager())
        manager->utilityStack()->setAnchor(nullptr);
    m_notice.reset();
    m_recovery.reset();
}

void InstallationPresentation::prepare(uint32_t generation, bool handshake)
{
    m_generation = generation;
    m_handshake = handshake;
    m_prepared.reset();
    installerChanged();
}

void InstallationPresentation::installerPrepared(uint32_t generation)
{
    m_prepared = generation;
    checkReadiness();
}

void InstallationPresentation::installerChanged()
{
    wm::WindowManager *manager = m_shell.windowManager();
    wm::Window *window = m_installer.window();
    if (manager && window && manager->utilityStack()->anchor() != window)
        manager->utilityStack()->setAnchor(window);
    const bool lost = m_hadOwner && !m_installer.hasOwner();
    m_hadOwner = m_installer.hasOwner();
    if (window) {
        m_retryDeadline.stop();
        if (m_recovery && m_recovery->isShown())
            m_recovery->hide();
    } else if (lost && (m_committed || !m_handshake)) {
        // A preparation with a handshake fails instead: ShellTransition aborts it.
        showRecovery(false);
    }
    checkReadiness();
}

void InstallationPresentation::checkReadiness()
{
    if (m_ready || m_generation == 0)
        return;
    wm::Window *window = m_installer.window();
    const bool installer = window && (!m_handshake || m_prepared == m_generation);
    const bool recovery = !m_handshake && m_recovery && m_recovery->wmWindow();
    if (!installer && !recovery)
        return;
    // The startup cover fades in the whole scene. A second fade would
    // snapshot a transparent window into its incoming frame.
    if (installer && !m_handshake) {
        if (auto *animation = dynamic_cast<scene::WindowAnimation *>(window->node()))
            animation->skip(scene::WindowAnimation::Type::Open);
    }
    m_ready = true;
    readinessChanged();
}

void InstallationPresentation::commit()
{
    m_committed = true;
    wm::WindowManager *manager = m_shell.windowManager();
    if (!manager)
        return;
    if (m_recovery && m_recovery->isShown()) {
        m_recovery->activate();
        return;
    }
    wm::Window *installer = m_installer.window();
    if (!installer)
        return;
    manager->utilityStack()->setAnchor(installer);
    // The scope change gave the focus to the most recent installation window,
    // a utility over the installer included; only none leaves it to the installer.
    if (!manager->activation()->activeWindow())
        manager->activation()->activate(installer);
}

void InstallationPresentation::openTerminal()
{
    const bool launched = launchUtility(kTerminal, [self = m_weak.getWeakPtr()](bool started) {
        if (self && !started)
            self->showNotice(tr("Terminal could not be opened."));
    });
    if (!launched)
        showNotice(tr("Terminal could not be opened."));
}

bool InstallationPresentation::launchUtility(const std::string &id, std::function<void(bool started)> done)
{
    if (id != kTerminal && id != kDiskUtility)
        return false;
    // Without a token the window would open as an ordinary desktop window.
    std::string token = m_shell.createUtilityStackToken();
    if (token.empty())
        return false;
    m_shell.launcher().launchSystem(id, {}, std::move(done), std::move(token));
    return true;
}

void InstallationPresentation::retry()
{
    // Unmapping the focused dialog can synchronously deliver focus and
    // pointer events. Finish dispatching the button event first.
    core::mainLoop()->post([self = m_weak.getWeakPtr()] {
        if (!self || !self->m_recovery || !self->m_recovery->isShown())
            return;
        self->m_recovery->hide();
        self->m_retryDeadline.start(10s);
        self->m_shell.launcher().launchSystem("tilanux-installer", {}, [self](bool started) {
            if (self && !started && !self->m_installer.window())
                self->showRecovery(false);
        });
    });
}

bool InstallationPresentation::isRecoveryShown() const
{
    return m_recovery && m_recovery->isShown();
}

void InstallationPresentation::present(ShellWindow &window, std::unique_ptr<ui::AlertView> alert)
{
    const int width = int(alert->preferredWidth());
    const int height = int(alert->heightForWidth(width)) + 1;
    auto *confirm = alert->confirm();
    window.setContentView(std::move(alert));
    if (auto *output = m_shell.output({})) {
        auto center = m_shell.workArea(*output).center();
        window.setGeometry({center.x() - width / 2, center.y() - height / 2, width, height});
    }
    window.show();
    window.activate();
    confirm->setFocus();
}

void InstallationPresentation::showRecovery(bool handoff)
{
    if (!m_recovery) {
        m_recovery = std::make_unique<ShellWindow>(&m_shell, wm::WindowRole::Normal);
        m_recovery->setDialog(true);
        // Part of this presentation: out of view once the desktop is shown.
        m_recovery->setPresentationScope(wm::PresentationScope::Installation);
        for (const auto key : {ui::key::Return, ui::key::KeypadEnter})
            m_recovery->window()->addShortcut(ui::NoModifier, key, [this] { retry(); });
        m_recovery->window()->setBackgroundColor(ui::ColorId::AlertBackground);
        m_subscriptions.push_back(m_recovery->mappedChanged.connect([this] { checkReadiness(); }));
    }
    auto alert = std::make_unique<ui::AlertView>();
    alert->title()->setText(handoff ? tr("The desktop could not start.") : tr("Installer is unavailable."));
    alert->setText(tr("Try opening Installer again or start the live desktop."));
    alert->confirm()->setText(tr("Retry"));
    alert->cancel()->setText(tr("Try Tilanux"));
    alert->confirm()->onClicked = [this] { retry(); };
    alert->cancel()->onClicked = [this] {
        if (m_tryDesktop)
            m_tryDesktop();
    };
    present(*m_recovery, std::move(alert));
    checkReadiness();
}

void InstallationPresentation::showNotice(const std::string &title)
{
    if (!m_notice) {
        m_notice = std::make_unique<ShellWindow>(&m_shell, wm::WindowRole::Normal);
        m_notice->setDialog(true);
        m_notice->setPresentationScope(wm::PresentationScope::Installation);
        m_notice->window()->setBackgroundColor(ui::ColorId::AlertBackground);
    }
    auto alert = std::make_unique<ui::AlertView>();
    alert->title()->setText(title);
    alert->setCancelVisible(false);
    alert->confirm()->setText(tr("OK"));
    alert->confirm()->onClicked = [self = m_weak.getWeakPtr()] {
        // As for Retry: the button's event finishes before the window goes.
        core::mainLoop()->post([self] {
            if (self && self->m_notice)
                self->m_notice->hide();
        });
    };
    present(*m_notice, std::move(alert));
}

} // namespace tilanux::shell
