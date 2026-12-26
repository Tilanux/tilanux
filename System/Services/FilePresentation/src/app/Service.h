// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "core/Common.h"
#include "model/FolderModel.h"

#include "base/DBus.h"
#include "base/PendingCalls.h"
#include "tilanux/system/Notifications.h"
#include "base/Timer.h"

#include <memory>
#include <string>
#include <vector>

namespace tilanux::ui {
class Application;
}

namespace fm {

class Dialogs;
class PreviewService;
class ChooserService;
class DesktopSurface;

// The resident file-presentation process: the system file chooser
// (org.tilanux.FileChooser), Quick Look (org.tilanux.FilePreview) and the
// desktop file surface on the session's trusted connection. Opening a folder
// from the desktop is handed to the Files browser over its stable service, so
// the browser can be absent without stopping the chooser, preview or desktop;
// a folder the browser does not open is reported to the user.
class Service : public FolderModelHost
{
public:
    Service(ui::Application& app, bool daemon, bool dbusActivated);
    ~Service() override;

    // Takes the D-Bus names; false if another instance holds them.
    bool registerServices();
    // Serves the session from its start until it ends.
    void startDaemon();
    // The desktop the session's daemon draws.
    DesktopSurface& desktop() const { return *m_desktop; }

    void scheduleIdleCheck();
    int exitCode() const { return m_exitCode; }

    // FolderModelHost: the desktop asks the process to open and act on files.
    void openFolders(const std::vector<std::string>& paths) override;
    void showProperties(const FileItemList& items) override;
    void showOpenWith(const std::string& url) override;
    void confirmDelete(const std::vector<std::string>& urls) override;
    void confirmEmptyTrash() override;
    void confirmLaunch(const std::string& path) override;
    void notify(const std::string& message) override;

private:
    void unregisterServices();
    bool isIdle() const;
    void quitIfIdle();
    void scheduleHeapTrim();
    void takeNamesWhenFree();
    void reportFoldersNotOpened(const base::dbus::Error& error);

    ui::Application& m_app;
    base::dbus::Connection* m_bus;
    tilanux::system::Notifications m_notifications;
    const bool m_daemon;
    const bool m_dbusActivated;
    std::unique_ptr<Dialogs> m_dialogs;
    std::unique_ptr<PreviewService> m_preview;
    std::unique_ptr<ChooserService> m_chooser;
    std::unique_ptr<DesktopSurface> m_desktop;
    base::dbus::NameWatch m_nameWatch;
    bool m_quitPending = false;
    base::Timer m_heapTrim;
    bool m_servicesRegistered = false;
    bool m_idleCheckScheduled = false;
    int m_exitCode = 0;
    std::vector<base::Subscription> m_subscriptions;
    std::shared_ptr<bool> m_alive = std::make_shared<bool>(true);
    // The browser's ShowFolders replies; last, so they are dropped before
    // anything their callbacks use.
    base::PendingCalls m_folderCalls;
};

} // namespace fm
