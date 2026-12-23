// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_MENUBAR_MENU_BAR_WINDOW_H_
#define TILANUX_SHELL_MENUBAR_MENU_BAR_WINDOW_H_

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/Geometry.h"
#include "base/Signal.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Menus/BarItem.h"
#include "Shells/Menus/MenuBar.h"
#include "Shells/Menus/MenuBarAppMenus.h"
#include "Shells/Menus/MenuBarPanels.h"

namespace tilanux::ui {
class Menu;
}

namespace tilanux::shell {

class ClockItem;
class DeviceUsage;
class VpnNotifier;
class ShellWindow;
class MenuBarBackdrop;
class StatusIcon;
class StatusItemsView;
class StopItem;
class SystemTrayView;
class Wallpaper;

class MenuBarWindow : public Component, public BarContext
{
public:
    // The items, heights and looks each presentation's bar has.
    enum class Configuration {
        Installation,
        Desktop,
    };

    static constexpr int kHeight = 24;
    static constexpr int kInstallationHeight = 26;
    bool installation() const override { return m_configuration == Configuration::Installation; }
    Configuration configuration() const { return m_configuration; }
    // Either way, any number of times: the bar keeps its window and app menus
    // and swaps the items, height and work-area reservation in this turn.
    void setConfiguration(Configuration configuration);
    // Shown only in the installation configuration.
    void setInputSource(const std::string &source);

    MenuBarWindow(Shell *shell, std::unique_ptr<MenuBar> menuBar,
                  Configuration configuration = Configuration::Desktop);
    ~MenuBarWindow() override;

    MenuBar &menuBar() { return *m_menuBar; }
    MenuBarBackdrop &backdrop() { return *m_backdrop; }
    // Null leaves the bar's contents to the theme.
    void setWallpaper(Wallpaper *wallpaper);
    DeviceUsage *deviceUsage() const { return m_deviceUsage.get(); }
    void setDeviceUsage(std::unique_ptr<DeviceUsage> usage);
    VpnNotifier &vpnNotifier() { return *m_vpnNotifier; }
    ShellWindow *window() const { return m_window.get(); }

    // A null setAppMenus() takes the app menus out, before their component
    // goes.
    MenuBarAppMenusHost appMenusHost();
    void setAppMenus(std::unique_ptr<MenuBarAppMenus> appMenus);

    void addPanels(MenuBarPanels *panels);
    void removePanels(MenuBarPanels *panels);
    void setIndicators(MenuBarIndicators *indicators);
    void togglePanel(MenuBarPanels::Panel panel);
    void closePanels();
    void closePopups();

    void setRecording(bool recording);
    std::function<void()> onStopRecording;
    void setAgentControl(bool active);
    std::function<void()> onStopAgentControl;

    SystemTrayView *tray() const { return m_tray; }
    StatusItemsView *statusItems() const { return m_statusItems; }
    StatusIcon *volumeIcon() const { return m_volume; }
    StatusIcon *bluetoothIcon() const { return m_bluetooth; }
    StatusIcon *networkIcon() const { return m_network; }
    StatusIcon *batteryIcon() const { return m_battery; }
    StatusIcon *controlIcon() const { return m_control; }
    ClockItem *clock() const { return m_clock; }
    ui::Menu *controlMenu() const { return m_controlMenu.get(); }
    bool lightContents() const override;
    ui::Color fill() const { return m_fill; }
    bool panelOpen() const;
    void updateClock();

private:
    class Root;

    void addDesktopItems();
    void removeDesktopItems();
    void addInputSource();
    void applyItemMetrics();
    void followStatusItems();
    StatusIcon *statusIcon(const char *name, MenuBarPanels::Panel panel, std::optional<MenuBar::Control> control);
    void updateGeometry();
    void updateLook();
    void updateIndicators();
    void updateBattery();
    void layoutRow();
    void armClock();
    void toggleControlMenu(StatusIcon *icon, MenuBar::Control control);
    void closeControlMenu();
    MenuBarPanels *panelsFor(MenuBarPanels::Panel panel) const;
    BarItem *itemFor(MenuBarPanels::Panel panel) const;
    void updateChecked();
    void updateMaterial();
    void updateStatusItemLimits();
    ui::RectF availableGeometry() const;

    Shell *m_shell;
    std::unique_ptr<MenuBar> m_menuBar;
    std::unique_ptr<MenuBarBackdrop> m_backdrop;
    std::unique_ptr<DeviceUsage> m_deviceUsage;
    std::unique_ptr<VpnNotifier> m_vpnNotifier;
    base::Subscription m_deviceUsageChanged;
    std::unique_ptr<ShellWindow> m_window;
    Root *m_root = nullptr;
    ui::View *m_menuSlot = nullptr;
    MenuBarAppMenus *m_appMenus = nullptr;
    StopItem *m_recording = nullptr;
    StopItem *m_agentControl = nullptr;
    StatusItemsView *m_statusItems = nullptr;
    SystemTrayView *m_tray = nullptr;
    Configuration m_configuration = Configuration::Desktop;
    std::string m_inputSource;
    base::Subscription m_statusItemsCommitted;
    StatusIcon *m_input = nullptr;
    StatusIcon *m_volume = nullptr;
    StatusIcon *m_bluetooth = nullptr;
    StatusIcon *m_network = nullptr;
    StatusIcon *m_battery = nullptr;
    StatusIcon *m_control = nullptr;
    ClockItem *m_clock = nullptr;
    std::unique_ptr<ui::Menu> m_controlMenu;
    StatusIcon *m_controlMenuIcon = nullptr;
    std::vector<MenuBarPanels *> m_panels;
    std::vector<base::Subscription> m_panelSubscriptions;
    MenuBarIndicators *m_indicators = nullptr;
    base::Subscription m_indicatorsChanged;
    // A wall-clock timerfd: it fires on the minute (or second) the clock
    // shows next, after a suspend, and whenever the system time is set.
    int m_clockFd = -1;
    int m_clockWatch = 0;
    bool m_lightContents = false;
    ui::Color m_fill {0, 0, 0, 0};
    // The glass last given to the bar's surface; empty bounds for none.
    struct Material {
        base::Rect bounds;
        bool lightContents = false;
        bool operator==(const Material &) const = default;
    };
    std::optional<Material> m_material;
    std::vector<base::Subscription> m_subscriptions;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_MENUBAR_MENU_BAR_WINDOW_H_
