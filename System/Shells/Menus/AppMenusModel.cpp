// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "Shells/Menus/AppMenusModel.h"

#include <algorithm>
#include <chrono>

#include "base/I18n.h"
#include "compositor/MenuModel.h"
#include "compositor/Surface.h"
#include "Shells/ApplicationTracking/TaskWindows.h"
#include "Shells/ApplicationTracking/TaskManager.h"
#include "Shells/Hosting/Shell.h"
#include "Shells/Menus/ApplicationMenu.h"
#include "Shells/Menus/MenuPopup.h"
#include "Shells/SystemIndicators/PowerActions.h"
#include "ui/Application.h"
#include "ui/Menu.h"
#include "wm/Window.h"
#include "wm/WindowManager.h"

using tilanux::i18n::format;
using tilanux::i18n::tr;

namespace tilanux::shell {

AppMenusModel::AppMenusModel(Shell *shell, AppMenuRegistrar *registrar, PowerActions *power)
    : m_shell(shell)
    , m_power(power)
    , m_userMenu(std::make_unique<ui::Menu>())
    , m_applicationRowMenu(std::make_unique<ui::Menu>())
{
    m_applicationMenu = std::make_unique<ApplicationMenu>(shell->bus(), shell->taskWindows(), shell->tasks(),
                                                          registrar);
    buildUserMenu();
    m_applicationRowMenu->onAboutToShow = [this] { fillApplicationMenu(); };
    m_userMenu->onClosed = [this] { menuClosed(); };
    m_applicationRowMenu->onClosed = [this] { menuClosed(); };
    m_rowsTimer.setSingleShot(true);
    m_rowsTimer.onTimeout = [this] { updateRows(); };

    m_subscriptions.push_back(m_applicationMenu->switched.connect([this] { updateShown(); }));
    m_subscriptions.push_back(m_applicationMenu->titleChanged.connect([this] { updateRows(); }));
    m_subscriptions.push_back(m_applicationMenu->activationRequested.connect([this](int32_t id) {
        if (m_shown != m_applicationMenu->menu())
            return;
        for (size_t i = 0; i < m_rows.size(); ++i) {
            if (m_rows[i].kind != Kind::User && m_rows[i].id == id)
                activationRequested(i);
        }
    }));

    TaskWindows &windows = shell->taskWindows();
    m_subscriptions.push_back(windows.activeWindowChanged.connect([this](uint64_t) { updateDesktop(); }));
    m_subscriptions.push_back(windows.windowChanged.connect([this](uint64_t, uint32_t changes) {
        updateDesktop();
        if (changes & kApplicationMenuChange)
            updateDesktopMenu();
    }));
    m_subscriptions.push_back(windows.windowRemoved.connect([this](uint64_t) { updateDesktop(); }));
    if (wm::WindowManager *manager = shell->windowManager()) {
        m_subscriptions.push_back(manager->activeWindowChanged.connect([this](wm::Window *) { updateDesktop(); }));
        m_subscriptions.push_back(manager->windowAdded.connect([this](wm::Window *) {
            updateDesktop();
            updateDesktopMenu();
        }));
        m_subscriptions.push_back(manager->windowRemoved.connect([this](wm::Window *) {
            updateDesktop();
            updateDesktopMenu();
        }));
    }

    m_subscriptions.push_back(ui::Application::instance()->languageChanged.connect([this] { retranslate(); }));

    updateDesktop();
    updateDesktopMenu();
    updateShown();
}

AppMenusModel::~AppMenusModel()
{
    if (m_utilities) {
        m_utilities->onClosed = nullptr;
        m_windows->onClosed = nullptr;
    }
    m_subscriptions.clear();
    m_shownSubscriptions.clear();
    m_popups.clear();
    m_userMenu->onClosed = nullptr;
    m_applicationRowMenu->onClosed = nullptr;
    m_userMenu->close();
    m_applicationRowMenu->close();
}

void AppMenusModel::setInstallation(std::function<void()> tryDesktop)
{
    m_tryDesktop = std::move(tryDesktop);
    if (!m_utilities) {
        m_utilities = std::make_unique<ui::Menu>();
        m_windows = std::make_unique<ui::Menu>();
        m_utilities->onClosed = m_windows->onClosed = [this] { menuClosed(); };
        m_utilities->onAboutToShow = [this] {
            m_utilities->clear();
            fillUtilities(*m_utilities);
        };
        m_windows->onAboutToShow = [this] {
            m_windows->clear();
            fillWindows(*m_windows);
        };
    }
    switched();
    m_popups.clear();
    retranslate();
    updateShown();
}

void AppMenusModel::setBusy(bool busy)
{
    if (busy == m_busy)
        return;
    m_busy = busy;
    m_userMenu->close();
    if (m_tryDesktop)
        m_utilities->close();
    m_userMenu->clear();
    buildUserMenu();
}

void AppMenusModel::launch(const std::string &id)
{
    auto &windows = m_shell->taskWindows();
    for (auto key : windows.windows()) {
        auto *window = windows.window(key);
        const auto entry = m_shell->tasks().entryForWindow(key);
        if (window && window->isTaskListWindow() && (window->appId == id || (entry && entry->id == id))) {
            windows.activate(key);
            return;
        }
    }
    m_shell->launcher().launchSystem(id);
}

void AppMenusModel::fillUtilities(ui::Menu &menu)
{
    menu.addItem(tr("Terminal"), [this] { launch("tilanux-terminal"); });
    const auto disk = menu.addItem(tr("Disk Utility"), [this] {
        if (!m_busy)
            launch("tilanux-disk-utility");
    });
    menu.setItemEnabled(disk, !m_busy);
}

void AppMenusModel::fillWindows(ui::Menu &menu)
{
    auto &windows = m_shell->taskWindows();
    const auto bring = menu.addItem(tr("Bring All to Front"), [&windows] {
        const auto active = windows.activeWindow();
        for (auto id : windows.windows()) {
            auto *window = windows.window(id);
            if (window && window->isTaskListWindow() && id != active)
                windows.activate(id);
        }
        if (windows.window(active))
            windows.activate(active);
    });
    bool installer = false;
    size_t count = 0;
    menu.addSeparator();
    for (auto id : windows.windows()) {
        auto *window = windows.window(id);
        if (!window || !window->isTaskListWindow())
            continue;
        ++count;
        installer |= window->appId == "tilanux-installer";
        const auto item = menu.addItem(window->title.empty() ? window->appId : window->title, [&windows, id] {
            if (windows.window(id))
                windows.activate(id);
        });
        menu.setItemChecked(item, id == windows.activeWindow());
    }
    menu.setItemEnabled(bring, count > 0);
    if (!installer)
        menu.addItem(tr("Open Installer"), [this] { launch("tilanux-installer"); });
}

void AppMenusModel::buildUserMenu()
{
    ui::Menu &menu = *m_userMenu;
    Shell *shell = m_shell;
    menu.addItem(tr("About Tilanux"), [shell] { shell->launcher().launchSystem("tilanux-system-information"); });
    if (m_tryDesktop) {
        menu.addSeparator();
        const auto attempt = menu.addItem(tr("Try Tilanux"), [this] {
            if (!m_busy && m_tryDesktop)
                m_tryDesktop();
        });
        menu.addSeparator();
        auto *power = m_power;
        const auto restart = menu.addItem(tr("Restart…"), [this, power] {
            if (!m_busy && power)
                power->request(PowerActions::Reboot);
        });
        const auto shutdown = menu.addItem(tr("Shut Down…"), [this, power] {
            if (!m_busy && power)
                power->request(PowerActions::Shutdown);
        });
        menu.setItemEnabled(attempt, !m_busy);
        menu.setItemEnabled(restart, power && !m_busy);
        menu.setItemEnabled(shutdown, power && !m_busy);
        return;
    }
    menu.addItem(tr("System Settings…"), [shell] { shell->openSettings(); });
    menu.addSeparator();
    PowerActions *power = m_power;
    const auto suspend = menu.addItem(tr("Suspend"), [this, power] {
        if (power && !m_busy)
            power->suspend();
    });
    menu.setItemEnabled(suspend, power && !m_busy);
    const auto restart = menu.addItem(tr("Restart…"), [this, power] {
        if (power && !m_busy)
            power->request(PowerActions::Reboot);
    });
    menu.setItemEnabled(restart, power && !m_busy);
    const auto shutdown = menu.addItem(tr("Shut Down…"), [this, power] {
        if (power && !m_busy)
            power->request(PowerActions::Shutdown);
    });
    menu.setItemEnabled(shutdown, power && !m_busy);
    menu.addSeparator();
    menu.addItem(tr("Lock Screen"), [power] {
        if (power)
            power->lockScreen();
    });
    const auto logout = menu.addItem(tr("Log Out…"), [this, power] {
        if (power && !m_busy)
            power->request(PowerActions::Logout);
    });
    menu.setItemEnabled(logout, power && !m_busy);
}

void AppMenusModel::retranslate()
{
    m_userMenu->close();
    m_userMenu->clear();
    buildUserMenu();
    m_applicationRowMenu->close();
    m_applicationMenu->retranslate();
    if (m_tryDesktop)
        updateRows();
}

void AppMenusModel::fillApplicationMenu()
{
    ui::Menu &menu = *m_applicationRowMenu;
    menu.clear();
    if (m_tryDesktop && m_desktop) {
        menu.addItem(tr("Open Installer"), [this] { launch("tilanux-installer"); });
        return;
    }
    ApplicationMenu *application = m_applicationMenu.get();
    const size_t hide = menu.addItem(format(tr("Hide {name}"), {{"name", application->title()}}),
                                     [application] { application->hideApplication(); });
    menu.addItem(tr("Hide Others"), [application] { application->hideOtherApplications(); });
    menu.addSeparator();
    const size_t quit = menu.addItem(tr("Quit"), [application] { application->quitApplication(); });
    menu.setItemEnabled(hide, !m_desktop);
    menu.setItemEnabled(quit, !m_desktop);
}

void AppMenusModel::updateDesktop()
{
    bool launchpad = false;
    if (const wm::WindowManager *manager = m_shell->windowManager()) {
        for (const wm::Window *window : manager->windows()) {
            if (window->role() == wm::WindowRole::Launchpad && window->isVisible())
                launchpad = true;
        }
    }
    TaskWindows &windows = m_shell->taskWindows();
    const TaskWindow *active = windows.window(windows.activeWindow());
    const bool desktop = !launchpad && !(active && active->isTaskListWindow());
    if (desktop == m_desktop)
        return;
    m_desktop = desktop;
    m_applicationMenu->setDesktop(desktop);
    updateShown();
}

void AppMenusModel::updateDesktopMenu()
{
    std::shared_ptr<compositor::MenuModel> mainMenu;
    if (const wm::WindowManager *manager = m_shell->windowManager()) {
        for (const wm::Window *window : manager->windows()) {
            compositor::Surface *surface = window->rootSurface();
            if (window->role() == wm::WindowRole::Desktop && surface && surface->mainMenu()) {
                mainMenu = surface->mainMenu();
                break;
            }
        }
    }
    if (mainMenu == m_desktopMainMenu)
        return;
    const bool wasShown = m_desktopMainMenu && m_shown == m_desktopMainMenu.get();
    std::shared_ptr<compositor::MenuModel> previous = std::exchange(m_desktopMainMenu, mainMenu);
    if (wasShown || m_desktop)
        updateShown();
}

void AppMenusModel::updateShown()
{
    compositor::MenuModel *shown = m_applicationMenu->menu();
    if (m_desktop)
        shown = m_tryDesktop ? nullptr : m_desktopMainMenu.get();

    // The previous menu's popups go after the view closed the open one: closing
    // a menu reaches the window manager, which may call back into here.
    std::map<int32_t, std::unique_ptr<MenuPopup>> previous;
    if (shown != m_shown) {
        m_shownSubscriptions.clear();
        m_shown = shown;
        watchShown();
        previous = std::move(m_popups);
        m_popups.clear();
    }
    switched();
    previous.clear();
    updateRows();
}

void AppMenusModel::watchShown()
{
    if (!m_shown)
        return;
    // An application may rebuild its bar one entry at a time.
    m_shownSubscriptions.push_back(m_shown->menuUpdated.connect([this](int32_t id) {
        if (id == 0)
            scheduleRows();
    }));
    m_shownSubscriptions.push_back(m_shown->itemChanged.connect([this](int32_t id) {
        const compositor::MenuItem *item = m_shown->item(id);
        if (item && item->parent == 0)
            scheduleRows();
    }));
}

void AppMenusModel::scheduleRows()
{
    if (!m_rowsTimer.isActive())
        m_rowsTimer.start(std::chrono::nanoseconds(0));
}

void AppMenusModel::updateRows()
{
    std::vector<Row> rows;
    rows.push_back({Kind::User, {}, -1});
    const std::string title = m_tryDesktop && m_desktop ? tr("Tilanux Utilities") : m_applicationMenu->title();
    if (!title.empty()) {
        rows.push_back({Kind::Application, title, -1});
        if (m_shown) {
            for (int32_t child : m_shown->root().children) {
                const compositor::MenuItem *item = m_shown->item(child);
                if (!item || !item->visible)
                    continue;
                if (item->role == compositor::MenuItem::Role::Application && rows[1].id < 0) {
                    rows[1].id = child;
                    if (m_tryDesktop && !item->label.empty())
                        rows[1].title = compositor::plainMenuLabel(item->label);
                } else if (m_tryDesktop && item->role == compositor::MenuItem::Role::Windows)
                    rows.push_back({Kind::Windows, tr("Window"), child});
                else if (m_tryDesktop && compositor::plainMenuLabel(item->label) == tr("Utilities"))
                    rows.push_back({Kind::Utilities, tr("Utilities"), child});
                else
                    rows.push_back({Kind::Menu, compositor::plainMenuLabel(item->label), child});
            }
        }
    }
    if (m_tryDesktop) {
        const auto beforeHelp = [&](const Row &row) {
            const auto *item = m_shown && row.id >= 0 ? m_shown->item(row.id) : nullptr;
            return item && item->role == compositor::MenuItem::Role::Help;
        };
        if (std::none_of(rows.begin(), rows.end(), [](const Row &row) { return row.kind == Kind::Windows; }))
            rows.insert(std::find_if(rows.begin(), rows.end(), beforeHelp), {Kind::Windows, tr("Window"), -1});
        if (std::none_of(rows.begin(), rows.end(), [](const Row &row) { return row.kind == Kind::Utilities; }))
            rows.insert(std::find_if(rows.begin(), rows.end(), [](const Row &row) { return row.kind == Kind::Windows; }),
                        {Kind::Utilities, tr("Utilities"), -1});
    }
    if (rows == m_rows)
        return;
    const std::vector<Row> previous = std::exchange(m_rows, std::move(rows));

    std::vector<std::unique_ptr<MenuPopup>> gone;
    std::map<int32_t, std::unique_ptr<MenuPopup>> carried;
    for (auto it = m_popups.begin(); it != m_popups.end();) {
        const bool kept = std::any_of(m_rows.begin(), m_rows.end(),
                                      [&](const Row &row) { return row.kind != Kind::User && row.id == it->first; });
        if (kept) {
            ++it;
            continue;
        }
        const std::optional<int32_t> id =
                it->second->menu().isOpen() ? successor(previous, it->first, carried) : std::nullopt;
        if (id) {
            it->second->rebind(*id);
            carried[*id] = std::move(it->second);
        } else {
            gone.push_back(std::move(it->second));
        }
        it = m_popups.erase(it);
    }
    m_popups.merge(carried);
    rowsChanged();
    gone.clear();
}

std::optional<int32_t> AppMenusModel::successor(const std::vector<Row> &previous, int32_t id,
                                                const std::map<int32_t, std::unique_ptr<MenuPopup>> &carried) const
{
    const auto old = std::find_if(previous.begin(), previous.end(),
                                  [&](const Row &row) { return row.kind != Kind::User && row.id == id; });
    if (old == previous.end())
        return std::nullopt;
    const auto fits = [&](size_t index) {
        const Row &row = m_rows[index];
        return row.kind == old->kind && row.title == old->title && row.id >= 0 && !m_popups.count(row.id)
                && !carried.count(row.id) && hasMenu(index);
    };
    const size_t index = size_t(old - previous.begin());
    if (index < m_rows.size() && fits(index))
        return m_rows[index].id;
    for (size_t i = 0; i < m_rows.size(); ++i) {
        if (fits(i))
            return m_rows[i].id;
    }
    return std::nullopt;
}

bool AppMenusModel::hasMenu(size_t row) const
{
    if (row >= m_rows.size())
        return false;
    if (m_rows[row].kind == Kind::Utilities || m_rows[row].kind == Kind::Windows)
        return true;
    if (m_rows[row].kind == Kind::User || (m_rows[row].kind == Kind::Application && m_rows[row].id < 0))
        return true;
    const compositor::MenuItem *item = m_shown ? m_shown->item(m_rows[row].id) : nullptr;
    return item && (item->hasSubmenu || !item->children.empty());
}

ui::Menu *AppMenusModel::menuAt(size_t row)
{
    if (!hasMenu(row))
        return nullptr;
    if (m_rows[row].kind == Kind::User)
        return m_userMenu.get();
    if (m_rows[row].kind == Kind::Application && m_rows[row].id < 0)
        return m_applicationRowMenu.get();
    const int32_t id = m_rows[row].id;
    if (id < 0)
        return m_rows[row].kind == Kind::Windows ? m_windows.get() : m_utilities.get();
    std::unique_ptr<MenuPopup> &popup = m_popups[id];
    if (!popup) {
        Shell *shell = m_shell;
        popup = std::make_unique<MenuPopup>(m_shown, id, [shell](const std::string &key, uint32_t modifiers) {
            return shell->shortcutText(key, modifiers, true);
        });
        if (m_rows[row].kind == Kind::Windows)
            popup->appendCommands = [this](ui::Menu &menu) { fillWindows(menu); };
        if (m_rows[row].kind == Kind::Utilities)
            popup->appendCommands = [this](ui::Menu &menu) { fillUtilities(menu); };
        popup->onClosed = [this] { menuClosed(); };
    }
    return &popup->menu();
}

std::optional<size_t> AppMenusModel::rowOf(const ui::Menu *menu) const
{
    for (size_t i = 0; i < m_rows.size(); ++i) {
        const Row &row = m_rows[i];
        if ((row.kind == Kind::Windows && menu == m_windows.get())
            || (row.kind == Kind::Utilities && menu == m_utilities.get()))
            return i;
        if (row.kind == Kind::User) {
            if (menu == m_userMenu.get())
                return i;
        } else if (row.kind == Kind::Application && row.id < 0) {
            if (menu == m_applicationRowMenu.get())
                return i;
        } else if (const auto it = m_popups.find(row.id); it != m_popups.end() && &it->second->menu() == menu) {
            return i;
        }
    }
    return std::nullopt;
}

void AppMenusModel::trigger(size_t row)
{
    if (row >= m_rows.size() || m_rows[row].kind != Kind::Menu || !m_shown)
        return;
    if (const compositor::MenuItem *item = m_shown->item(m_rows[row].id); item && item->enabled)
        m_shown->activate(item->id);
}

} // namespace tilanux::shell
