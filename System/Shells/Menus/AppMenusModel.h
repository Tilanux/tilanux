// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef TILANUX_SHELL_MENUBAR_APP_MENUS_MODEL_H_
#define TILANUX_SHELL_MENUBAR_APP_MENUS_MODEL_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/Signal.h"
#include "base/Timer.h"

namespace tilanux::ui {
class Menu;
}

namespace tilanux::compositor {
class MenuModel;
}

namespace tilanux::shell {

class ApplicationMenu;
class AppMenuRegistrar;
class MenuPopup;
class PowerActions;
class Shell;

class AppMenusModel
{
public:
    enum class Kind {
        User,
        // A heading that runs its command when chosen, with no menu.
        Command,
        Windows,
        Application,
        Menu,
    };

    // What the bar offers while the installation presentation is shown.
    struct InstallationCommands {
        std::function<void()> tryDesktop;
        std::function<void()> openTerminal;
    };

    struct Row {
        Kind kind = Kind::Menu;
        // With the exporter's "_" mnemonic markers removed.
        std::string title;
        // The dbusmenu entry of a Menu row, or of the application's own menu
        // on the Application row; -1 otherwise.
        int32_t id = -1;

        bool operator==(const Row &) const = default;
    };

    // `registrar` and `power` may be null.
    AppMenusModel(Shell *shell, AppMenuRegistrar *registrar, PowerActions *power);
    ~AppMenusModel();

    AppMenusModel(const AppMenusModel &) = delete;
    AppMenusModel &operator=(const AppMenusModel &) = delete;

    const std::vector<Row> &rows() const { return m_rows; }
    size_t count() const { return m_rows.size(); }

    bool hasMenu(size_t row) const;
    // Null for a plain action; made on first use and kept until the bar
    // switches.
    ui::Menu *menuAt(size_t row);
    std::optional<size_t> rowOf(const ui::Menu *menu) const;
    void trigger(size_t row);
    // The command set of the presentation being committed: null gives the
    // desktop's. Rows and menus are rebuilt in this turn.
    void setInstallationCommands(std::optional<InstallationCommands> commands);
    bool isInstallation() const { return m_installation.has_value(); }
    // An installation job that is not idle: power commands and Try Tilanux are
    // unavailable.
    void setBusy(bool busy);

    bool isDesktop() const { return m_desktop; }

    base::Signal<> rowsChanged;
    // Comes before rowsChanged.
    base::Signal<> switched;
    base::Signal<size_t> activationRequested;
    base::Signal<> menuClosed;

    compositor::MenuModel *desktopMainMenu() const { return m_desktopMainMenu.get(); }

private:
    void buildUserMenu();
    void fillWindows(ui::Menu &menu);
    std::optional<InstallationCommands> m_installation;
    bool m_busy = false;
    std::unique_ptr<ui::Menu> m_windows;
    void retranslate();
    void fillApplicationMenu();
    void updateDesktop();
    void updateDesktopMenu();
    void updateShown();
    void watchShown();
    void scheduleRows();
    void updateRows();
    std::optional<int32_t> successor(const std::vector<Row> &previous, int32_t id,
                                     const std::map<int32_t, std::unique_ptr<MenuPopup>> &carried) const;

    Shell *m_shell;
    PowerActions *m_power;
    std::unique_ptr<ApplicationMenu> m_applicationMenu;
    bool m_desktop = false;

    std::shared_ptr<compositor::MenuModel> m_desktopMainMenu;

    // Null for a bar with the name alone.
    compositor::MenuModel *m_shown = nullptr;
    std::vector<base::Subscription> m_shownSubscriptions;
    std::vector<Row> m_rows;
    base::Timer m_rowsTimer;

    std::unique_ptr<ui::Menu> m_userMenu;
    std::unique_ptr<ui::Menu> m_applicationRowMenu;
    // By entry id.
    std::map<int32_t, std::unique_ptr<MenuPopup>> m_popups;
    std::vector<base::Subscription> m_subscriptions;
};

} // namespace tilanux::shell

#endif // TILANUX_SHELL_MENUBAR_APP_MENUS_MODEL_H_
