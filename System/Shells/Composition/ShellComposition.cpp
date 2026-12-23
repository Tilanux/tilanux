// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Composition/ShellComposition.h"

#include "accelerators/AcceleratorController.h"
#include "accelerators/AcceleratorDelegate.h"
#include "base/DBus.h"
#include "input/KeyboardSettings.h"
#include "runtime/MainLoop.h"
#include "Shells/Desktop/DesktopShell.h"
#include "runtime/Preferences.h"
#include "input/Seat.h"
#include "Shells/Notifications/Notifications.h"
#include "Shells/Wallpaper/Wallpaper.h"
#include "Shells/ApplicationTracking/TaskManager.h"
#include "Shells/SystemIndicators/controlcenter/ControlCenter.h"
#include "Shells/NotResponding/NotRespondingSheets.h"
#include "Shells/Menus/AppMenusView.h"
#include "Shells/OnScreenDisplay/OSD.h"
#include "Shells/ScreenCapture/ScreenCapture.h"
#include "Shells/ScreenCapture/ScreenGrabber.h"
#include "Shells/AuthorizationPrompts/SecretPrompts.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/SystemIndicators/DeviceUsage.h"
#include "Shells/Menus/MenuBar.h"
#include "Shells/Menus/MenuBarWindow.h"
#include "Shells/SystemIndicators/VpnNotifier.h"

namespace tilanux::shell {

ComposedShell composeShell(const ShellEnvironment &environment, ScreenCaptureServices capture, bool liveMedium,
                           bool publish, const CompositorBindings &bindings)
{
    ComposedShell composed;
    composed.shell = std::make_unique<Shell>(environment);
    const Presentation presentation = liveMedium ? Presentation::InstallationShell : Presentation::DesktopShell;
    composed.composition = composed.shell->addComponent(
            std::make_unique<ShellComposition>(*composed.shell, std::move(capture), presentation, publish));
    composed.composition->bindCompositor(bindings);
    return composed;
}

void ShellComposition::bindCompositor(const CompositorBindings &bindings)
{
    accelerators::AcceleratorController *accelerators = bindings.accelerators;
    accelerators::DBusAcceleratorDelegate *delegate = bindings.acceleratorDelegate;
    onDesktopReady = [accelerators, delegate](DesktopShell &views) {
        accelerators->focusMenu = {};
        auto *desktop = &views;
        delegate->launchpadToggle = [desktop] { desktop->toggleLaunchpad(); };
        delegate->clipboardToggle = [desktop] { desktop->toggleClipboard(); };
        accelerators->focusNotification = [desktop] { desktop->focusNotification(); };
    };
    // A desktop presentation is created with the composition, before this.
    if (m_desktop)
        onDesktopReady(*m_desktop);
    MenuBarWindow *bar = m_bar.get();
    if (bar->installation()) {
        accelerators->focusMenu = [this] { menus().open(0, true); };
        input::KeyboardSettings *keyboard = bindings.keyboard;
        const auto updateInput = [bar, keyboard] {
            if (bar->installation())
                bar->setInputSource(keyboard->layout());
        };
        m_subscriptions.push_back(keyboard->layoutChanged.connect(updateInput));
        updateInput();
    }
}

ShellComposition::ShellComposition(Shell &shell, ScreenCaptureServices capture,
                                   Presentation presentation, bool publish)
    : m_shell(shell)
    , m_publish(publish)
    , m_wallpaper(std::make_unique<Wallpaper>(&shell))
    , m_notifications(std::make_unique<Notifications>(shell.bus(), shell.applications(), &shell.tasks(),
                                                       Notifications::Files::defaults(), &shell.launcher()))
    , m_osd(std::make_unique<Osd>(&shell, createSessionOsdLevels(shell.bus())))
    , m_sheets(std::make_unique<NotRespondingSheets>(&shell))
    , m_secrets(SecretPrompts::create(&shell))
{
    capture.dock = [this] { return m_desktop ? m_desktop->captureDock() : std::nullopt; };
    capture.desktop = [this](wm::Window *desktop, const std::string &output) {
        return m_wallpaper->desktopCaptureSource(desktop, output);
    };
    m_capture = std::make_unique<ScreenCapture>(&shell, std::move(capture));
    auto *screenshot = m_capture.get();

    auto menu = std::make_unique<MenuBar>(
            shell.bus(), shell.bus() ? base::dbus::Connection::system(core::mainLoop()) : nullptr,
            &shell.tasks(), preferencesFile("shell"));
    m_bar = std::make_unique<MenuBarWindow>(&shell, std::move(menu), presentation == Presentation::InstallationShell);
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

    if (presentation == Presentation::DesktopShell)
        activateDesktop();
    else {
        m_menus->model().setInstallation([this] {
            if (m_installer.empty())
                requestDesktop();
            else
                m_shell.bus()->emitSignal("/LiveShell", "org.tilanux.LiveShell", "TryRequested");
        });
        m_notifications->banners().setBannersSuppressed(true);
        m_wallpaper->setStaticPresentation(true);
        if (publish && shell.bus())
            startInstallation();
    }
    if (publish) {
        m_osd->registerService();
        screenshot->registerService();
        m_secrets->start();
        m_notifications->registerServices();
        bar->menuBar().registerServices();
    }
}

DesktopShell &ShellComposition::activateDesktop()
{
    if (!m_desktop) {
        if (m_bar->installation()) {
            m_bar->activateDesktop();
            m_menus->model().setInstallation({});
        }
        m_desktop = std::make_unique<DesktopShell>(m_shell, *m_wallpaper, *m_bar, *m_notifications, m_publish);
        m_wallpaper->setStaticPresentation(false);
        m_notifications->banners().setBannersSuppressed(false);
        if (onDesktopReady)
            onDesktopReady(*m_desktop);
    }
    return *m_desktop;
}

ShellComposition::~ShellComposition()
{
    if (m_live)
        m_shell.bus()->releaseName("org.tilanux.LiveShell");
    m_subscriptions.clear();
    m_desktop.reset();
    m_bar->onStopRecording = {};
    m_bar->setIndicators(nullptr);
    m_bar->removePanels(m_controls.get());
    m_controls->setDeviceUsersSource({});
    // Capture queries the optional desktop and wallpaper while it is alive.
    m_capture.reset();
}

} // namespace tilanux::shell
