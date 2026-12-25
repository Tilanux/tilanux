// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#ifndef APPLICATION_H
#define APPLICATION_H

#include <memory>
#include <string>
#include <vector>

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/SessionLanguage.h"
#include "base/Timer.h"

#include "ProcessManager.h"
#include "SessionRole.h"

class Application
{
public:
    Application(int argc, char** argv, tilanux::base::EventLoop& loop);
    ~Application();

    int exec() { return m_loop.run(); }

    void logout() { m_processManager->logout(); }
    void powerOff();
    bool suspend();
    void startDesktopProcess() { m_processManager->startDesktopProcess(); }

private:
    void endSessionOnTerminationSignals();
    void exportSession();
    void requestEnd(std::function<void()> action, std::function<void()> denied = {});
    void reboot(tilanux::base::dbus::MethodCall request);
    tilanux::base::dbus::PendingCall m_installationCheck;
    void initEnvironments();
    void initLanguage();
    bool syncDBusEnvironment();
    void importSystemdEnvironment();
    void createConfigDirectory();
    int runSync(const std::string& program, const std::vector<std::string>& args);

private:
    tilanux::base::EventLoop& m_loop;
    SessionRole m_role = SessionRole::Desktop;
    std::unique_ptr<ProcessManager> m_processManager;
    std::unique_ptr<tilanux::base::dbus::Object> m_sessionObject;
    std::unique_ptr<tilanux::base::SessionLanguage> m_language;
    tilanux::base::Timer m_startTimer;
    int m_terminationWatch = 0;
};

#endif // APPLICATION_H
