// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/ShellComposition.h"

#include "CompositorOptions.h"
#include "accelerators/AcceleratorController.h"
#include "accelerators/AcceleratorDelegate.h"
#include "base/DBus.h"
#include "input/KeyboardSettings.h"
#include "input/Seat.h"
#include "runtime/MainLoop.h"
#include "runtime/Preferences.h"
#include "Shells/ApplicationTracking/TaskManager.h"
#include "Shells/AuthorizationPrompts/SecretPrompts.h"
#include "Shells/Clipboard/ClipboardHistory.h"
#include "Shells/Composition/ShellTransition.h"
#include "Shells/Desktop/DesktopPresentation.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/Menus/MenuBar.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "Shells/Notifications/Notifications.h"
#include "Shells/NotResponding/NotRespondingSheets.h"
#include "Shells/OnScreenDisplay/OSD.h"
#include "Shells/ScreenCapture/ScreenCapture.h"
#include "Shells/ScreenCapture/ScreenGrabber.h"
#include "Shells/SystemIndicators/controlcenter/ControlCenter.h"
#include "Shells/SystemIndicators/DeviceUsage.h"
#include "Shells/SystemIndicators/VpnNotifier.h"
#include "Shells/Wallpaper/Wallpaper.h"

namespace tilanux::shell {

ComposedShell composeShell(const ShellEnvironment &environment, ScreenCaptureServices capture,
                           core::SessionRole role, bool publish, const CompositorBindings &bindings)
{
    ComposedShell composed;
    composed.shell = std::make_unique<Shell>(environment);
    composed.composition = composed.shell->addComponent(
            std::make_unique<ShellComposition>(*composed.shell, std::move(capture), role, publish));
    composed.composition->bindCompositor(bindings);
    return composed;
}

void ShellComposition::bindCompositor(const CompositorBindings &bindings)
{
    m_accelerators = bindings.accelerators;
    m_acceleratorDelegate = bindings.acceleratorDelegate;
    if (m_acceleratorDelegate) {
        m_acceleratorDelegate->desktopShown = [this] { return desktop() != nullptr; };
        m_acceleratorDelegate->launchpadToggle = [this] {
            if (DesktopPresentation *shown = desktop())
                shown->toggleLaunchpad();
        };
        m_acceleratorDelegate->clipboardToggle = [this] {
            if (DesktopPresentation *shown = desktop())
                shown->toggleClipboard();
        };
    }
    if (m_accelerators) {
        m_accelerators->focusNotification = [this] {
            if (DesktopPresentation *shown = desktop())
                shown->focusNotification();
        };
        // F10 opens the installation bar; on the desktop it stays the window's.
        m_accelerators->canFocusMenu = [this] { return m_bar->installation(); };
        m_accelerators->focusMenu = [this] {
            if (m_bar->installation())
                menus().open(0, true);
        };
    }
    if (input::KeyboardSettings *keyboard = bindings.keyboard) {
        MenuBarWindow *bar = m_bar.get();
        // The bar shows the layout in the installation configuration only.
        const auto updateInput = [bar, keyboard] { bar->setInputSource(keyboard->layout()); };
        m_subscriptions.push_back(keyboard->layoutChanged.connect(updateInput));
        updateInput();
    }
    m_transition->setSecurePresentation(bindings.securePresentation);
}

ShellComposition::ShellComposition(Shell &shell, ScreenCaptureServices capture, core::SessionRole role, bool publish)
    : m_shell(shell)
    , m_wallpaper(std::make_unique<Wallpaper>(&shell))
    , m_notifications(std::make_unique<Notifications>(shell.bus(), shell.applications(), &shell.tasks(),
                                                       Notifications::Files::defaults(), &shell.launcher()))
    , m_osd(std::make_unique<Osd>(&shell, createSessionOsdLevels(shell.bus())))
    , m_sheets(std::make_unique<NotRespondingSheets>(&shell))
    , m_secrets(SecretPrompts::create(&shell))
{
    // Task 2.2 replaces this with one composition per role; for now the
    // Installation role drives the installation presentation and every other
    // role the desktop, reproducing the previous live-medium behaviour.
    const bool liveMedium = role == core::SessionRole::Installation;

    capture.dock = [this] {
        DesktopPresentation *shown = m_transition ? desktop() : nullptr;
        return shown ? shown->captureDock() : std::nullopt;
    };
    capture.desktop = [this](wm::Window *desktop, const std::string &output) {
        return m_wallpaper->desktopCaptureSource(desktop, output);
    };
    m_capture = std::make_unique<ScreenCapture>(&shell, std::move(capture));
    auto *screenshot = m_capture.get();

    auto menu = std::make_unique<MenuBar>(
            shell.bus(), shell.bus() ? base::dbus::Connection::system(core::mainLoop()) : nullptr,
            &shell.tasks(), preferencesFile("shell"));
    m_bar = std::make_unique<MenuBarWindow>(&shell, std::move(menu),
                                            liveMedium ? MenuBarWindow::Configuration::Installation
                                                       : MenuBarWindow::Configuration::Desktop);
    auto *bar = m_bar.get();
    bar->setWallpaper(m_wallpaper.get());
    auto menus = std::make_unique<AppMenusView>(&shell, bar->appMenusHost());
    m_menus = menus.get();
    bar->setAppMenus(std::move(menus));
    bar->setRecording(screenshot->isRecording());
    bar->onStopRecording = [screenshot] { screenshot->stopRecording(); };
    m_subscriptions.push_back(screenshot->recordingChanged.connect(
            [bar, screenshot] { bar->setRecording(screenshot->isRecording()); }));
    m_controls = ControlCenter::create(&shell, bar->menuBar(), &m_notifications->settings());
    auto *controlCenter = m_controls.get();
    bar->addPanels(controlCenter);
    bar->setIndicators(controlCenter);
    m_subscriptions.push_back(controlCenter->vpnFailed.connect(
            [bar](const std::string &name, const std::string &message) { bar->vpnNotifier().vpnFailed(name, message); }));
    if (DeviceUsage *usage = bar->deviceUsage()) {
        controlCenter->setDeviceUsersSource([usage] {
            std::vector<DeviceUser> users;
            for (const DeviceUsage::Application &application : usage->applications())
                users.push_back({application.name, application.icon, application.camera, application.microphone,
                                 application.systemAudio});
            return users;
        });
        m_subscriptions.push_back(
                usage->applicationsChanged.connect([controlCenter] { controlCenter->deviceUsersChanged(); }));
    }
    m_clipboard = std::make_unique<ClipboardHistory>(shell.bus(), *shell.seat()->selection());

    m_transition = std::make_unique<ShellTransition>(
            shell,
            ShellTransition::SharedComponents {*m_wallpaper, *m_notifications, *m_bar, *m_menus, *m_clipboard},
            liveMedium, publish);
    if (publish) {
        m_osd->registerService();
        screenshot->registerService();
        m_secrets->start();
        m_notifications->registerServices();
        bar->menuBar().registerServices();
        m_clipboard->registerService();
    }
}

ShellComposition::~ShellComposition()
{
    // The compositor outlives the shell: nothing it calls may reach this.
    if (m_acceleratorDelegate) {
        m_acceleratorDelegate->desktopShown = {};
        m_acceleratorDelegate->launchpadToggle = {};
        m_acceleratorDelegate->clipboardToggle = {};
    }
    if (m_accelerators) {
        m_accelerators->focusNotification = {};
        m_accelerators->canFocusMenu = {};
        m_accelerators->focusMenu = {};
    }
    m_subscriptions.clear();
    // The presentations go before the shared components they use.
    m_transition.reset();
    m_bar->onStopRecording = {};
    m_bar->setIndicators(nullptr);
    m_bar->removePanels(m_controls.get());
    m_controls->setDeviceUsersSource({});
    // Capture queries the optional desktop and wallpaper while it is alive.
    m_capture.reset();
}

DesktopPresentation *ShellComposition::desktop() const
{
    return m_transition->desktop();
}

bool ShellComposition::readyForStartup() const
{
    return m_wallpaper->isReady() && m_transition->model().committed().has_value();
}

} // namespace tilanux::shell
