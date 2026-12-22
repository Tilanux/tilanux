// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "core/Common.h"
#include "views/FolderWindow.h"

#include "base/DBus.h"
#include "tilanux/system/Notifications.h"
#include "base/ThreadPool.h"
#include "base/Timer.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace tilanux::ui {
class Application;
class TrustedConnection;
}

namespace fm {

class Dialogs;
class PreviewService;
class ChooserService;
class DesktopWindow;

// The file manager process: its windows, its D-Bus services
// (org.tilanux.FileManager, org.freedesktop.FileManager1, Quick Look and,
// for the session's daemon, the portal's file dialogs) and when it ends.
class Application : public FileManagerHost
{
public:
    Application(ui::Application& app, bool daemon, bool dbusActivated);
    ~Application() override;

    // Takes the D-Bus names; false if another instance holds them.
    bool registerServices();
    // Serves the session from its start until it ends, with or without windows.
    void startDaemon();
    bool connectDesktop(int socket);
    void followDesktop();
    void showDesktopWindow();

    void scheduleIdleCheck();
    int exitCode() const { return m_exitCode; }

    // org.tilanux.FileManager
    void openFiles(const std::vector<std::string>& paths);
    void moveToTrash(const std::vector<std::string>& paths);
    void emptyTrash();
    // org.freedesktop.FileManager1
    void showItems(const std::vector<std::string>& urls);
    void showItemProperties(const std::vector<std::string>& urls);

    FolderWindow* openWindow(const std::string& path, const std::vector<std::string>& selection = {});
    Dialogs& dialogs() const { return *m_dialogs; }
    const std::vector<std::unique_ptr<FolderWindow>>& windows() const { return m_windows; }

    // FileManagerHost.
    FolderWindow* openFolderWindow(const FolderPage::Start& start, ui::Window* from) override;
    void openFolders(const std::vector<std::string>& paths) override;
    void showProperties(const FileItemList& items, ui::Window* parent) override;
    void showOpenWith(const std::string& url, ui::Window* parent) override;
    void confirmDelete(const std::vector<std::string>& urls, ui::Window* parent) override;
    void confirmEmptyTrash(ui::Window* parent) override;
    void confirmLaunch(const std::string& path, ui::Window* parent) override;
    void windowClosed(FolderWindow* window) override;
    void openDiskImageWindow(const std::string& path) override;

    // The paths and URLs of a command line or a D-Bus call as URLs: ~ and relative paths resolved.
    static std::vector<std::string> toUrls(const std::vector<std::string>& inputs);

private:
    void unregisterServices();
    void exportObjects();
    bool isIdle() const;
    void quitIfIdle();
    void scheduleHeapTrim();
    void takeNamesWhenFree();

    ui::Application& m_app;
    base::dbus::Connection* m_bus;
    tilanux::system::Notifications m_notifications;
    const bool m_daemon;
    const bool m_dbusActivated;
    std::unique_ptr<Dialogs> m_dialogs;
    std::vector<std::unique_ptr<FolderWindow>> m_windows;
    // Disk images' arrangements being read for their windows, by URL.
    std::map<std::string, base::Job> m_diskImageReads;
    std::unique_ptr<base::dbus::Object> m_fileManager;
    std::unique_ptr<base::dbus::Object> m_freedesktop;
    std::unique_ptr<PreviewService> m_preview;
    std::unique_ptr<ChooserService> m_chooser;
    std::unique_ptr<ui::TrustedConnection> m_trustedConnection;
    void activateDesktop();
    std::unique_ptr<DesktopWindow> m_desktop;
    base::dbus::Match m_desktopChanged;
    base::dbus::PendingCall m_desktopQuery;
    base::dbus::NameWatch m_nameWatch;
    bool m_quitPending = false;
    base::Timer m_heapTrim;
    bool m_servicesRegistered = false;
    bool m_idleCheckScheduled = false;
    int m_exitCode = 0;
    std::vector<base::Subscription> m_subscriptions;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
};

} // namespace fm
