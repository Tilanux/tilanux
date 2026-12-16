// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "Backend.h"
#include "base/Process.h"
#include "ui/Window.h"

#include <map>

class InstallerWindow
{
public:
    explicit InstallerWindow(Backend& backend);
    ~InstallerWindow();
    bool publishPreferences(tilanux::base::dbus::Connection* bus);
    void activate();
    void diskUtility();
    void terminal();
    void network();
    void startup();
    void diagnostics();
    void power(bool restart);

private:
    class Page;
    Page* page(const std::string& title, const std::string& detail);
    void render();
    void error(std::string reason);
    void languages();
    void fit();
    void launch(tilanux::base::Process& process, const std::string& program,
                const std::vector<std::string>& arguments = {});
    Backend& m_backend;
    tilanux::ui::Window m_window;
    tilanux::base::Subscription m_screens;
    bool m_dark = false;
    std::map<std::string, std::string> m_language;
    std::unique_ptr<tilanux::base::dbus::Object> m_appearance;
    std::unique_ptr<tilanux::base::dbus::Object> m_locale;
    tilanux::base::Process m_disk;
    tilanux::base::Process m_terminal;
    tilanux::base::Process m_network;
};
