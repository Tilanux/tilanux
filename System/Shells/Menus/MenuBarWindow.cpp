// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Menus/MenuBarWindow.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <optional>
#include <utility>

#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include "base/DBus.h"
#include "base/I18n.h"
#include "base/Locale.h"
#include "runtime/MainLoop.h"
#include "tilanux/powerprofiles/PowerProfiles.h"
#include "Shells/Hosting/ShellData.h"
#include "Shells/Hosting/ShellWindow.h"
#include "Shells/Menus/ClockFormat.h"
#include "Shells/SystemIndicators/DeviceUsage.h"
#include "Shells/Menus/MenuBarBackdrop.h"
#include "Shells/SystemIndicators/StatusIcon.h"
#include "Shells/SystemIndicators/StatusItemsView.h"
#include "Shells/SystemIndicators/SystemTrayView.h"
#include "Shells/SystemIndicators/VpnNotifier.h"
#include "platform/EmbeddedWindow.h"
#include "ui/CellLayout.h"
#include "ui/Menu.h"
#include "ui/Path.h"
#include "render/Renderer.h"
#include "ui/Theme.h"
#include "wm/StatusItems.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

using tilanux::i18n::tr;

namespace tilanux::shell {

using Panel = MenuBarPanels::Panel;


class MenuBarWindow::Root final : public ui::RowLayout
{
public:
    explicit Root(MenuBarWindow *bar)
        : m_bar(bar)
    {
        setName("menubar");
        setSpacing(0);
    }

    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const ui::PointerEvent &) override { m_bar->closePopups(); }

    void layout() override
    {
        ui::RowLayout::layout();
        if (ui::Theme::generation() != m_themeGeneration) {
            m_themeGeneration = ui::Theme::generation();
            core::mainLoop()->post([bar = m_bar, alive = std::weak_ptr<bool>(m_bar->m_alive)] {
                if (alive.lock())
                    bar->updateLook();
            });
        }
    }

    void childrenLaidOut() override
    {
        if (m_bar->m_statusItems)
            m_bar->m_statusItems->placeItems();
        m_bar->updateMaterial();
    }

private:
    MenuBarWindow *m_bar;
    uint64_t m_themeGeneration = 0;
};

class MenuSlot final : public ui::View
{
protected:
    void layout() override
    {
        for (const auto &child : children())
            child->setGeometry(localRect());
    }
};

MenuBarWindow::MenuBarWindow(Shell *shell, std::unique_ptr<MenuBar> menuBar, Configuration configuration)
    : m_shell(shell)
    , m_menuBar(std::move(menuBar))
    , m_backdrop(std::make_unique<MenuBarBackdrop>())
    , m_configuration(configuration)
{
    base::dbus::Connection *bus = m_shell->bus();
    m_vpnNotifier = std::make_unique<VpnNotifier>(bus);
    m_vpnNotifier->openSettings = [shell] { shell->openSettings({"-m", "vpn"}); };
    m_window = std::make_unique<ShellWindow>(shell, wm::WindowRole::Panel);
    m_window->setFocusPolicy(wm::FocusPolicy::NoFocus);
    m_window->window()->setBackgroundColor(ui::Color {0, 0, 0, 0});
    auto root = std::make_unique<Root>(this);
    m_root = root.get();

    m_menuSlot = m_root->addChild<MenuSlot>();
    m_menuSlot->setName("app-menus");
    ui::LayoutHints fill;
    fill.fillWidth = true;
    fill.fillHeight = true;
    m_menuSlot->setLayoutHints(fill);
    m_menuSlot->setClipsChildren(true);

    m_recording = m_root->addChild<StopItem>(this);
    m_recording->setName("recording");
    m_recording->setVisible(false);
    m_recording->onClicked = [this](const ui::PointerEvent &) {
        closePopups();
        if (onStopRecording)
            onStopRecording();
    };
    m_agentControl = m_root->addChild<StopItem>(this);
    m_agentControl->setName("agent-control");
    m_agentControl->setVisible(false);
    m_agentControl->onClicked = [this](const ui::PointerEvent &) {
        closePopups();
        if (onStopAgentControl)
            onStopAgentControl();
    };

    if (installation())
        addInputSource();
    else
        addDesktopItems();
    m_network = statusIcon("network", Panel::Network, MenuBar::Control::WiFi);
    m_battery = statusIcon("battery", Panel::Battery, MenuBar::Control::Battery);
    m_battery->setIconWidth(BarContext::kIconSize + 6);
    m_control = statusIcon("control", Panel::ControlCenter, std::nullopt);
    m_clock = m_root->addChild<ClockItem>(this);
    applyItemMetrics();
    m_clock->onClicked = [this](const ui::PointerEvent &) { togglePanel(Panel::NotificationCenter); };
    m_clock->onPreferredWidthChanged = [this] { layoutRow(); };

    m_window->setContentView(std::move(root));

    m_clockFd = timerfd_create(CLOCK_REALTIME, TFD_CLOEXEC | TFD_NONBLOCK);
    if (m_clockFd >= 0) {
        m_clockWatch = core::mainLoop()->watch(m_clockFd, EPOLLIN, [this](uint32_t) {
            uint64_t expirations = 0;
            // Fails with ECANCELED when the system time was set.
            [[maybe_unused]] const ssize_t size = read(m_clockFd, &expirations, sizeof(expirations));
            updateClock();
        });
    }
    m_subscriptions.push_back(m_menuBar->timeFormatChanged.connect([this] { updateClock(); }));

    Battery &battery = m_menuBar->battery();
    m_subscriptions.push_back(battery.changed.connect([this] { updateBattery(); }));
    m_subscriptions.push_back(battery.showPercentageChanged.connect([this] { updateBattery(); }));
    m_subscriptions.push_back(m_menuBar->powerProfiles().activeProfileChanged.connect([this] { updateBattery(); }));
    m_subscriptions.push_back(m_menuBar->controlsChanged.connect([this] {
        updateBattery();
        updateIndicators();
    }));

    m_subscriptions.push_back(m_backdrop->changed.connect([this] { updateLook(); }));
    if (bus)
        setDeviceUsage(DeviceUsage::create(&m_shell->tasks()));
    m_subscriptions.push_back(m_shell->outputsChanged.connect([this] { updateGeometry(); }));
    m_subscriptions.push_back(m_window->mappedChanged.connect([this] { updateLook(); }));

    updateGeometry();
    updateBattery();
    updateIndicators();
    updateLook();
    updateClock();
    m_window->show();
    if (!installation()) {
        followStatusItems();
        updateStatusItemLimits();
        updateLook();
    }
}

MenuBarWindow::~MenuBarWindow()
{
    if (m_controlMenu) {
        m_controlMenu->onClosed = nullptr;
        m_controlMenu->close();
    }
    m_subscriptions.clear();
    m_statusItemsCommitted.reset();
    m_panelSubscriptions.clear();
    m_indicatorsChanged.reset();
    m_deviceUsageChanged.reset();
    m_backdrop->follow(nullptr);
    if (wm::StatusItems *items = m_shell->windowManager() ? m_shell->windowManager()->statusItems() : nullptr)
        items->setBar(nullptr, nullptr);
    m_window.reset();
    if (m_clockWatch)
        core::mainLoop()->unwatch(m_clockWatch);
    if (m_clockFd >= 0)
        close(m_clockFd);
}

void MenuBarWindow::setInputSource(const std::string &source)
{
    m_inputSource = source;
    if (!m_input)
        return;
    m_input->setLabel(source);
    m_input->setVisible(installation() && !source.empty());
    layoutRow();
}

void MenuBarWindow::addInputSource()
{
    m_input = m_root->addChild<StatusIcon>(this);
    m_input->setName("input-source");
    m_input->setIconWidth(0);
    m_input->setLabel(m_inputSource);
    m_input->setVisible(!m_inputSource.empty());
    m_input->onClicked = [this](const ui::PointerEvent &) {
        closePopups();
        m_shell->openSettings({"-m", "keyboard"});
    };
}

void MenuBarWindow::applyItemMetrics()
{
    if (installation()) {
        m_network->setIconWidth(17);
        m_control->setIconWidth(0);
        m_control->setIconName({});
        m_clock->setInsets(BarContext::kHighlightGap / 2, 9);
    } else {
        m_network->setIconWidth(BarContext::kIconSize);
        m_control->setIconWidth(BarContext::kIconSize);
        m_control->setIconName("control");
        m_clock->setInsets(BarContext::kHighlightGap / 2,
                           BarContext::kEdgeMargin - (BarContext::kItemGap - BarContext::kHighlightGap) / 2);
    }
}

void MenuBarWindow::followStatusItems()
{
    wm::StatusItems *items = m_shell->windowManager() ? m_shell->windowManager()->statusItems() : nullptr;
    if (!items)
        return;
    if (installation()) {
        m_statusItemsCommitted.reset();
        items->setBar(nullptr, nullptr);
        return;
    }
    items->setBar(m_window->surface(), m_window->shellSurface());
    m_statusItemsCommitted = items->committed.connect([this] { m_window->requestFrame(); });
}

StatusIcon *MenuBarWindow::statusIcon(const char *name, Panel panel, std::optional<MenuBar::Control> control)
{
    StatusIcon *icon = m_root->addChild<StatusIcon>(this);
    icon->setName(name);
    icon->onClicked = [this, icon, panel, control](const ui::PointerEvent &event) {
        if (!installation() && event.button == ui::MouseButton::Right && control)
            toggleControlMenu(icon, *control);
        else
            togglePanel(panel);
    };
    icon->onPreferredWidthChanged = [this] { layoutRow(); };
    return icon;
}

void MenuBarWindow::addDesktopItems()
{
    auto *shell = m_shell;
    m_statusItems = m_root->addChild<StatusItemsView>(
            this, shell->windowManager() ? shell->windowManager()->statusItems() : nullptr);
    m_statusItems->setName("status-items");
    m_statusItems->onWidthChanged = [this] { layoutRow(); };

    SystemTrayView::Host trayHost;
    trayHost.closePanels = [this] {
        closePanels();
        closeControlMenu();
    };
    trayHost.closeAppMenus = [this] {
        if (m_appMenus)
            m_appMenus->closeMenu();
    };
    trayHost.closePopups = [this] { closePopups(); };
    trayHost.availableGeometry = [this] { return availableGeometry(); };
    trayHost.origin = [this] {
        const base::Point origin = m_window->geometry().topLeft();
        return ui::PointF {double(origin.x()), double(origin.y())};
    };
    trayHost.shortcutText = [shell](const std::string &key, uint32_t modifiers) {
        return shell->shortcutText(key, modifiers, false);
    };
    m_tray = m_root->addChild<SystemTrayView>(this, &m_menuBar->systemTray(), std::move(trayHost));
    m_tray->setName("tray");
    m_tray->onCountChanged = [this] { layoutRow(); };

    m_volume = statusIcon("volume", Panel::Volume, MenuBar::Control::Sound);
    m_bluetooth = statusIcon("bluetooth", Panel::Bluetooth, MenuBar::Control::Bluetooth);
}

void MenuBarWindow::removeDesktopItems()
{
    // The items may be what dispatches the current event: they go on the
    // next loop turn.
    std::vector<std::shared_ptr<ui::View>> retired;
    for (ui::View *item : std::initializer_list<ui::View *> {std::exchange(m_statusItems, nullptr),
                                                             std::exchange(m_tray, nullptr),
                                                             std::exchange(m_volume, nullptr),
                                                             std::exchange(m_bluetooth, nullptr)}) {
        if (item)
            retired.push_back(std::shared_ptr<ui::View>(m_root->takeChild(item)));
    }
    core::mainLoop()->post([retired = std::move(retired)] {});
}

void MenuBarWindow::setConfiguration(Configuration configuration)
{
    if (configuration == m_configuration)
        return;
    closePopups();
    m_configuration = configuration;
    if (installation()) {
        removeDesktopItems();
        addInputSource();
    } else {
        std::shared_ptr<ui::View> input(m_root->takeChild(std::exchange(m_input, nullptr)));
        core::mainLoop()->post([input] {});
        addDesktopItems();
    }
    for (auto *item : {m_network, m_battery, m_control})
        m_root->raiseChild(item);
    m_root->raiseChild(m_clock);
    applyItemMetrics();
    updateGeometry();
    updateBattery();
    updateIndicators();
    followStatusItems();
    updateStatusItemLimits();
    updateLook();
    if (m_appMenus)
        m_appMenus->barChanged();
}

void MenuBarWindow::updateGeometry()
{
    const Shell::Output *output = m_shell->output({});
    if (!output)
        return;
    closePopups();
    const int height = installation() ? kInstallationHeight : kHeight;
    m_window->setOutput(output->name);
    m_window->setGeometry(base::Rect(output->bounds.x(), output->bounds.y(), output->bounds.width(), height));
    m_window->setExclusiveZone(wm::ScreenEdge::Top, height);
    updateStatusItemLimits();
    updateMaterial();
}

void MenuBarWindow::updateStatusItemLimits()
{
    wm::StatusItems *items = m_shell->windowManager() ? m_shell->windowManager()->statusItems() : nullptr;
    if (!items || !m_window)
        return;
    const base::Rect geometry = m_window->geometry();
    items->setBarOrigin(geometry.topLeft());
    items->setLimits(geometry.height(), std::max(geometry.height(), geometry.width() / 3));
}

void MenuBarWindow::setWallpaper(Wallpaper *wallpaper)
{
    m_backdrop->follow(wallpaper);
}

bool MenuBarWindow::lightContents() const
{
    return m_lightContents;
}

bool MenuBarWindow::panelOpen() const
{
    for (MenuBarPanels *panels : m_panels) {
        for (Panel panel : {Panel::ControlCenter, Panel::Network, Panel::Bluetooth, Panel::Volume, Panel::Battery,
                            Panel::NotificationCenter}) {
            if (panels->hasPanel(panel) && panels->isOpen(panel))
                return true;
        }
    }
    return false;
}

void MenuBarWindow::updateLook()
{
    const bool dark = ui::Theme::current().darkMode;
    const bool opaque = render::opaqueBackdrop().has_value();
    bool light = m_backdrop->isValid() ? m_backdrop->useLightForeground() : dark;
    m_fill = {0, 0, 0, 0};
    if (opaque) {
        m_fill = dark ? ui::Color::rgb(0x202020) : ui::Color::rgb(0xDADADA);
        light = dark;
    }
    m_window->window()->setBackgroundColor(m_fill);
    m_lightContents = light;
    updateMaterial();
    if (m_appMenus)
        m_appMenus->barChanged();
    if (m_tray) {
        m_tray->barChanged();
        m_statusItems->barChanged();
    }
    if (wm::StatusItems *items = m_shell->windowManager() ? m_shell->windowManager()->statusItems() : nullptr) {
        items->setAppearance(light, textColor().argb());
    }
    for (StatusIcon *icon : {m_input, m_volume, m_bluetooth, m_network, m_battery, m_control})
        if (icon)
            icon->updateLook();
    m_clock->updateLook();
    m_recording->updateLook();
    m_agentControl->updateLook();
}

// One continuous rectangle of frosted glass under the whole bar, tinted
// for the foreground the wallpaper calls for; an opaque backdrop takes the
// plain fill of updateLook() instead.
void MenuBarWindow::updateMaterial()
{
    if (!m_window || !m_root)
        return;
    const bool opaque = render::opaqueBackdrop().has_value();
    const base::Rect geometry = m_window->geometry();
    Material material;
    if (!opaque && geometry.width() > 0 && geometry.height() > 0) {
        material.bounds = base::Rect(0, 0, geometry.width(), geometry.height());
        material.lightContents = m_lightContents;
    }
    if (m_material && *m_material == material)
        return;
    m_material = material;
    if (material.bounds.isEmpty()) {
        m_window->setBackgroundBlur(base::Rect(), 0);
        return;
    }
    const auto glass = surfaceGlass(material.lightContents, ui::SurfaceRole::MenuBar);
    m_window->setBackgroundBlur(material.bounds, 0, glass);
}

void MenuBarWindow::updateBattery()
{
    const Battery &battery = m_menuBar->battery();
    const bool powerSaver = m_menuBar->powerProfiles().activeProfile() == "power-saver";
    m_battery->showBattery(battery, battery.showPercentage(), powerSaver);
    if (!installation() && !m_menuBar->isControlShown(MenuBar::Control::Battery))
        m_battery->setVisible(false);
    layoutRow();
}

void MenuBarWindow::setIndicators(MenuBarIndicators *indicators)
{
    m_indicatorsChanged.reset();
    m_indicators = indicators;
    if (m_indicators)
        m_indicatorsChanged = m_indicators->changed.connect([this] { updateIndicators(); });
    updateIndicators();
}

void MenuBarWindow::updateIndicators()
{
    if (!installation()) {
        const MenuBarIndicators::Audio audio = m_indicators ? m_indicators->audio() : MenuBarIndicators::Audio();
        m_volume->setVisible(audio.hasSink && m_menuBar->isControlShown(MenuBar::Control::Sound));
        const double level = audio.hasSink ? audio.volume * 100.0 : -1;
        const char *volumeIcon = level <= 0 ? "audio-volume-muted-symbolic"
                : level <= 25              ? "audio-volume-low-symbolic"
                : level <= 75              ? "audio-volume-medium-symbolic"
                                           : "audio-volume-high-symbolic";
        m_volume->setIconName(audio.hasSink && !audio.muted ? volumeIcon : "audio-volume-muted-symbolic");
    }
    auto network = m_indicators ? m_indicators->network() : MenuBarIndicators::Network();
    if (installation())
        network.wired = false;
    m_network->showNetwork(network);
    if (!installation() && !m_menuBar->isControlShown(MenuBar::Control::WiFi))
        m_network->setVisible(false);
    if (!installation()) {
        m_bluetooth->showBluetooth(m_indicators ? m_indicators->bluetooth() : MenuBarIndicators::Bluetooth());
        if (!m_menuBar->isControlShown(MenuBar::Control::Bluetooth))
            m_bluetooth->setVisible(false);
    }
    layoutRow();
}

void MenuBarWindow::setDeviceUsage(std::unique_ptr<DeviceUsage> usage)
{
    m_deviceUsageChanged.reset();
    m_deviceUsage = std::move(usage);
    const auto update = [this] {
        const DeviceUsage *usage = m_deviceUsage.get();
        m_control->setIndicatorColor(usage && usage->camera()            ? std::optional<ui::Color>(ui::accent::green)
                                     : usage && usage->microphone()    ? std::optional<ui::Color>(ui::accent::orange)
                                     : usage && usage->systemAudio()   ? std::optional<ui::Color>(ui::accent::purple)
                                                                       : std::nullopt);
        layoutRow();
    };
    if (m_deviceUsage)
        m_deviceUsageChanged = m_deviceUsage->usesChanged.connect(update);
    update();
}

void MenuBarWindow::setRecording(bool recording)
{
    m_recording->setVisible(recording);
    layoutRow();
}

void MenuBarWindow::setAgentControl(bool active)
{
    m_agentControl->setVisible(active);
    layoutRow();
}

void MenuBarWindow::layoutRow()
{
    if (!m_clock)
        return;
    const auto preferred = [](ui::View *view, double width) {
        ui::LayoutHints hints;
        hints.preferredWidth = width;
        hints.fillHeight = true;
        if (view->layoutHints().preferredWidth != width || !view->layoutHints().fillHeight)
            view->setLayoutHints(hints);
    };
    const auto *usage = m_deviceUsage.get();
    m_control->setVisible(!installation() || (usage && (usage->camera() || usage->microphone() || usage->systemAudio())));
    preferred(m_recording, m_recording->preferredWidth());
    preferred(m_agentControl, m_agentControl->preferredWidth());
    if (!installation()) {
        m_statusItems->setVisible(m_statusItems->count() > 0);
        preferred(m_statusItems, m_statusItems->preferredWidth());
        m_tray->setVisible(m_tray->count() > 0);
        preferred(m_tray, m_tray->preferredWidth());
    }
    for (StatusIcon *icon : {m_input, m_volume, m_bluetooth, m_network, m_battery, m_control})
        if (icon)
            preferred(icon, icon->preferredWidth());
    preferred(m_clock, m_clock->preferredWidth());
    m_root->requestLayout();
}

void MenuBarWindow::updateClock()
{
    const auto now = std::chrono::system_clock::now();
    const int64_t seconds = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    const base::Locale locale(m_menuBar->timeLocale());
    m_clock->setText(locale.toString(base::DateTime::fromSecondsSinceEpoch(seconds), m_menuBar->timeFormat()));
    armClock();
}

void MenuBarWindow::armClock()
{
    if (m_clockFd < 0)
        return;
    timespec now {};
    clock_gettime(CLOCK_REALTIME, &now);
    const time_t period = clock_format::showsSeconds(m_menuBar->timeFormat()) ? 1 : 60;
    itimerspec spec {};
    spec.it_value.tv_sec = (now.tv_sec / period + 1) * period;
    timerfd_settime(m_clockFd, TFD_TIMER_ABSTIME | TFD_TIMER_CANCEL_ON_SET, &spec, nullptr);
}

void MenuBarWindow::addPanels(MenuBarPanels *panels)
{
    if (!panels || std::find(m_panels.begin(), m_panels.end(), panels) != m_panels.end())
        return;
    m_panels.push_back(panels);
    m_panelSubscriptions.push_back(panels->panelsChanged.connect([this] { updateChecked(); }));
    updateChecked();
}

void MenuBarWindow::removePanels(MenuBarPanels *panels)
{
    const auto it = std::find(m_panels.begin(), m_panels.end(), panels);
    if (it == m_panels.end())
        return;
    m_panelSubscriptions.erase(m_panelSubscriptions.begin() + (it - m_panels.begin()));
    m_panels.erase(it);
    updateChecked();
}

MenuBarPanels *MenuBarWindow::panelsFor(Panel panel) const
{
    for (MenuBarPanels *panels : m_panels) {
        if (panels->hasPanel(panel))
            return panels;
    }
    return nullptr;
}

BarItem *MenuBarWindow::itemFor(Panel panel) const
{
    switch (panel) {
    case Panel::ControlCenter:
        return m_control;
    case Panel::Network:
        return m_network;
    case Panel::Bluetooth:
        return m_bluetooth;
    case Panel::Volume:
        return m_volume;
    case Panel::Battery:
        return m_battery;
    case Panel::NotificationCenter:
        return m_clock;
    }
    return nullptr;
}

void MenuBarWindow::updateChecked()
{
    for (Panel panel : {Panel::ControlCenter, Panel::Network, Panel::Bluetooth, Panel::Volume, Panel::Battery,
                        Panel::NotificationCenter}) {
        MenuBarPanels *panels = panelsFor(panel);
        if (auto *item = itemFor(panel))
            item->setChecked(panels && panels->isOpen(panel));
    }
}

void MenuBarWindow::togglePanel(Panel panel)
{
    MenuBarPanels *panels = panelsFor(panel);
    if (!panels)
        return;
    if (!itemFor(panel))
        return;
    const bool wasOpen = panels->isOpen(panel);
    closePopups();
    if (wasOpen)
        return;
    BarItem *item = itemFor(panel);
    const ui::PointF origin = item->mapToWindow({0, 0});
    const base::Rect anchor(int(std::lround(origin.x)), int(std::lround(origin.y)),
                            int(std::lround(item->geometry().width)), int(std::lround(item->geometry().height)));
    panels->openPanel(panel, m_window.get(), anchor);
}

void MenuBarWindow::closePanels()
{
    for (MenuBarPanels *panels : m_panels)
        panels->closePanels();
}

void MenuBarWindow::toggleControlMenu(StatusIcon *icon, MenuBar::Control control)
{
    const bool wasOpen = m_controlMenu && m_controlMenu->isOpen() && m_controlMenuIcon == icon;
    closePopups();
    if (wasOpen)
        return;

    // The previous menu goes on the next loop turn: it may be closing.
    if (m_controlMenu) {
        m_controlMenu->onClosed = nullptr;
        core::mainLoop()->post([menu = std::shared_ptr<ui::Menu>(std::move(m_controlMenu))] {});
    }
    m_controlMenu = std::make_unique<ui::Menu>();
    ui::Menu &menu = *m_controlMenu;
    if (control == MenuBar::Control::Battery) {
        Battery &battery = m_menuBar->battery();
        const size_t percentage = menu.addItem(tr("Show Percentage"),
                                               [&battery] { battery.setShowPercentage(!battery.showPercentage()); });
        menu.setItemChecked(percentage, battery.showPercentage());
        menu.addSeparator();
    }
    menu.addItem(tr("Remove"), [menuBar = m_menuBar.get(), control] { menuBar->setControlShown(control, false); });
    menu.onClosed = [this] {
        if (StatusIcon *icon = std::exchange(m_controlMenuIcon, nullptr))
            icon->setContextMenuPressed(false);
    };

    m_controlMenuIcon = icon;
    icon->setContextMenuPressed(true);
    menu.setAvailableGeometry(availableGeometry());
    menu.popupAt(icon->window(), icon->mapToWindow({icon->leftInset(), icon->geometry().height}));
}

void MenuBarWindow::closeControlMenu()
{
    if (m_controlMenu && m_controlMenu->isOpen())
        m_controlMenu->close();
}

void MenuBarWindow::closePopups()
{
    closePanels();
    closeControlMenu();
    if (m_appMenus)
        m_appMenus->closeMenu();
    if (m_tray)
        m_tray->closeMenu();
}

MenuBarAppMenusHost MenuBarWindow::appMenusHost()
{
    MenuBarAppMenusHost host;
    host.bar = this;
    host.menuBar = m_menuBar.get();
    host.closePanels = [this] {
        closePanels();
        closeControlMenu();
    };
    host.closeTrayMenu = [this] { if (m_tray) m_tray->closeMenu(); };
    host.availableGeometry = [this] { return availableGeometry(); };
    return host;
}

void MenuBarWindow::setAppMenus(std::unique_ptr<MenuBarAppMenus> appMenus)
{
    if (m_appMenus) {
        m_appMenus->closeMenu();
        m_appMenus->setVisible(false);
        std::shared_ptr<ui::View> retired(m_menuSlot->takeChild(m_appMenus));
        core::mainLoop()->post([retired] {});
        m_appMenus = nullptr;
    }
    if (!appMenus)
        return;
    m_appMenus = appMenus.get();
    m_menuSlot->addChild(std::move(appMenus));
    m_appMenus->barChanged();
    m_menuSlot->requestLayout();
}

ui::RectF MenuBarWindow::availableGeometry() const
{
    const Shell::Output *output = m_shell->output(m_window->outputName());
    if (!output)
        return {};
    // The bar spans the whole output width, so only a top or bottom dock limits its menus.
    const base::Rect area = m_shell->workArea(*output);
    const base::Rect bounds = output->bounds;
    const base::Point origin = m_window->geometry().topLeft();
    return {double(bounds.x() - origin.x()), double(area.y() - origin.y()), double(bounds.width()),
            double(area.height())};
}

} // namespace tilanux::shell
