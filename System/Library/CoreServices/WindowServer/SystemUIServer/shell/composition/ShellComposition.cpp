// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "shell/composition/ShellComposition.h"

#include "base/DBus.h"
#include "core/MainLoop.h"
#include "shell/composition/DesktopShell.h"
#include "core/Preferences.h"
#include "input/Seat.h"
#include "shell/notification/Notifications.h"
#include "shell/wallpaper/Wallpaper.h"
#include "shell/common/TaskManager.h"
#include "shell/controlcenter/ControlCenter.h"
#include "shell/notresponding/NotRespondingSheets.h"
#include "shell/menubar/AppMenusView.h"
#include "shell/osd/OSD.h"
#include "shell/screenshot/ScreenCapture.h"
#include "shell/screenshot/ScreenGrabber.h"
#include "shell/secrets/SecretPrompts.h"
#include "shell/Shell.h"
#include "shell/ShellWindow.h"
#include "shell/menubar/DeviceUsage.h"
#include "shell/menubar/MenuBar.h"
#include "shell/menubar/MenuBarWindow.h"
#include "shell/menubar/VpnNotifier.h"

namespace tilanux::shell {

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
    m_bar = std::make_unique<MenuBarWindow>(&shell, std::move(menu));
    auto *bar = m_bar.get();
    bar->setWallpaper(m_wallpaper.get());
    bar->setInstallation(presentation == Presentation::InstallationShell);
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
            m_bar->setInstallation(false);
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
