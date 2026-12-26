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
#include "Shells/Desktop/DesktopPresentation.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Installation/InstallationComposition.h"
#include "Shells/Installation/InstallerConnection.h"
#include "Shells/Menus/AppMenusModel.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/Menus/MenuBar.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "Shells/Notifications/Notifications.h"
#include "Shells/NotResponding/NotRespondingSheets.h"
#include "Shells/OnScreenDisplay/OSD.h"
#include "Shells/ScreenCapture/ScreenCapture.h"
#include "Shells/ScreenCapture/ScreenGrabber.h"
#include "Shells/Setup/SetupComposition.h"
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
        m_acceleratorDelegate->desktopShown = [this] { return m_desktop != nullptr; };
        m_acceleratorDelegate->launchpadToggle = [this] {
            if (m_desktop)
                m_desktop->toggleLaunchpad();
        };
        m_acceleratorDelegate->clipboardToggle = [this] {
            if (m_desktop)
                m_desktop->toggleClipboard();
        };
    }
    if (m_accelerators) {
        m_accelerators->focusNotification = [this] {
            if (m_desktop)
                m_desktop->focusNotification();
        };
        // F10 opens the installation or setup bar; on the desktop it stays the
        // window's.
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
}

ShellComposition::ShellComposition(Shell &shell, ScreenCaptureServices capture, core::SessionRole role, bool publish)
    : m_shell(shell)
    , m_role(role)
    , m_wallpaper(std::make_unique<Wallpaper>(&shell))
    , m_notifications(std::make_unique<Notifications>(shell.bus(), shell.applications(), &shell.tasks(),
                                                       Notifications::Files::defaults(), &shell.launcher()))
    , m_osd(std::make_unique<Osd>(&shell, createSessionOsdLevels(shell.bus())))
    , m_sheets(std::make_unique<NotRespondingSheets>(&shell))
    , m_secrets(SecretPrompts::create(&shell))
{
    const bool desktop = role == core::SessionRole::Desktop;

    capture.dock = [this] {
        DesktopPresentation *shown = m_desktop.get();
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
                                            desktop ? MenuBarWindow::Configuration::Desktop
                                                    : MenuBarWindow::Configuration::Installation);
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

    // One composition for the role. Installation and Setup show the softened
    // wallpaper backdrop with banners suppressed; the desktop shows its own.
    switch (role) {
    case core::SessionRole::Desktop: {
        m_wallpaper->setStaticPresentation(false);
        // No requestDesktopSurface: on an installed system Files shows its
        // desktop surface unasked.
        DesktopPresentation::Services services {*m_wallpaper, *m_bar, *m_notifications, *m_clipboard, {}, publish};
        m_desktop = std::make_unique<DesktopPresentation>(shell, std::move(services));
        break;
    }
    case core::SessionRole::Installation: {
        m_notifications->banners().setBannersSuppressed(true);
        m_wallpaper->setStaticPresentation(true);
        m_wallpaper->prepareStaticPresentation();
        AppMenusModel::InstallationCommands commands;
        commands.openTerminal = [this] {
            if (m_installation)
                m_installation->openTerminal();
        };
        m_menus->model().setInstallationCommands(std::move(commands));
        m_installer = std::make_unique<InstallerConnection>(shell);
        InstallationComposition::Services services {*m_installer,
                                                    [&shell](const std::string &id, std::string token,
                                                             std::function<void(bool started)> done) {
                                                        shell.launcher().launchSystem(id, {}, std::move(done),
                                                                                      std::move(token));
                                                    }};
        m_installation = std::make_unique<InstallationComposition>(shell, std::move(services));
        break;
    }
    case core::SessionRole::Setup: {
        m_notifications->banners().setBannersSuppressed(true);
        m_wallpaper->setStaticPresentation(true);
        m_wallpaper->prepareStaticPresentation();
        // The installation/setup bar without a Terminal heading: setup offers
        // no terminal.
        m_menus->model().setInstallationCommands(AppMenusModel::InstallationCommands {});
        m_setup = std::make_unique<SetupComposition>(shell, shell.greeterSocket());
        break;
    }
    case core::SessionRole::Login:
        break;
    }

    if (publish) {
        m_osd->registerService();
        screenshot->registerService();
        m_secrets->start();
        m_notifications->registerServices();
        bar->menuBar().registerServices();
        m_clipboard->registerService();
        if (m_installation)
            m_installation->registerService();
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
    // The bar keeps no command of a composition that goes.
    m_menus->model().setInstallationCommands(std::nullopt);
    // The role compositions go before the shared components they use.
    m_desktop.reset();
    m_setup.reset();
    m_installation.reset();
    m_installer.reset();
    m_bar->onStopRecording = {};
    m_bar->setIndicators(nullptr);
    m_bar->removePanels(m_controls.get());
    m_controls->setDeviceUsersSource({});
    // Capture queries the optional desktop and wallpaper while it is alive.
    m_capture.reset();
}

bool ShellComposition::readyForStartup() const
{
    if (!m_wallpaper->isReady())
        return false;
    switch (m_role) {
    case core::SessionRole::Desktop:
        return m_desktop && m_desktop->isReady();
    case core::SessionRole::Installation:
        return m_wallpaper->isStaticPresentationPrepared() && m_installation && m_installation->isReady();
    case core::SessionRole::Setup:
        return m_wallpaper->isStaticPresentationPrepared() && m_setup && m_setup->isReady();
    case core::SessionRole::Login:
        break;
    }
    return true;
}

} // namespace tilanux::shell
