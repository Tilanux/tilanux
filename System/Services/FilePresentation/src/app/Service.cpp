// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "app/Service.h"

#include "app/ChooserService.h"
#include "app/PreviewService.h"
#include "dialogs/Dialogs.h"
#include "desktop/DesktopSurface.h"
#include "core/Launcher.h"
#include "model/FolderModel.h"
#include "ops/Operations.h"

#include "base/EventLoop.h"
#include "base/I18n.h"
#include "ui/Application.h"
#include "ui/Window.h"

#include <thread>

#ifdef __GLIBC__
#include <malloc.h>
#endif

using tilanux::i18n::tr;

namespace fm {

static constexpr const char* kServiceName = "org.tilanux.FilePresentation";
static constexpr const char* kPreviewServiceName = "org.tilanux.FilePreview";
static constexpr const char* kChooserServiceName = "org.tilanux.FileChooser";
static constexpr const char* kFreedesktopServiceName = "org.freedesktop.FileManager1";

Service::Service(ui::Application& app, bool daemon, bool dbusActivated)
    : m_app(app)
    , m_bus(app.sessionBus())
    , m_notifications(m_bus)
    , m_daemon(daemon)
    , m_dbusActivated(dbusActivated)
    , m_dialogs(std::make_unique<Dialogs>())
    , m_desktop(std::make_unique<DesktopSurface>(*this))
{
    m_dialogs->onChanged = [this] { scheduleIdleCheck(); };
    launcher::setActivationTokenSource([](std::function<void(const std::string&)> done) {
        for (ui::Window* window : ui::Application::instance()->windows()) {
            if (window->isActive() && !window->isPopup()) {
                window->requestActivationToken(std::move(done));
                return;
            }
        }
        done(std::string());
    });
    m_subscriptions.push_back(
            OperationsClient::instance().activeTaskCountChanged.connect([this](int) { scheduleIdleCheck(); }));

    m_heapTrim.setSingleShot(true);
    m_heapTrim.setInterval(std::chrono::seconds(10));
    m_heapTrim.onTimeout = [this] {
        if (!isIdle())
            return;
#ifdef __GLIBC__
        std::thread([] { malloc_trim(0); }).detach();
#endif
    };
}

Service::~Service()
{
    *m_alive = false;
    // Before the services and the notifications its window uses.
    m_desktop.reset();
}

bool Service::registerServices()
{
    if (m_servicesRegistered)
        return true;
    if (!m_bus)
        return false;

    // A private name marks the resident process, so a second launch forwards
    // to it rather than fighting over the capability names.
    if (!m_bus->requestName(kServiceName))
        return false;

    if (!m_preview) {
        m_preview = std::make_unique<PreviewService>(m_bus);
        m_preview->onVisibilityChanged = [this](bool) { scheduleIdleCheck(); };
    }
    m_bus->requestName(kPreviewServiceName);

    if (!m_chooser)
        m_chooser = std::make_unique<ChooserService>(m_bus);
    m_bus->requestName(kChooserServiceName);

    m_servicesRegistered = true;
    return true;
}

void Service::unregisterServices()
{
    if (!m_servicesRegistered)
        return;
    m_bus->releaseName(kServiceName);
    m_bus->releaseName(kPreviewServiceName);
    m_bus->releaseName(kChooserServiceName);
    m_servicesRegistered = false;
}

void Service::startDaemon()
{
    if (registerServices())
        return;
    takeNamesWhenFree();
}

// An instance started before the session's daemon gives the names up once it
// is idle, and the daemon takes them over then.
void Service::takeNamesWhenFree()
{
    m_nameWatch = m_bus->watchName(kServiceName, [this, alive = m_alive](const std::string& owner) {
        if (!*alive || !owner.empty())
            return;
        base::EventLoop::current()->post([this, alive] {
            if (*alive && registerServices())
                m_nameWatch = {};
        });
    });
}

// Opening a folder is the browser's job; ShowFolders is D-Bus activatable, so
// an installed browser starts to answer it. The reply is awaited: without a
// browser the bus refuses the call, and the user is told why nothing opened.
void Service::openFolders(const std::vector<std::string>& paths)
{
    if (!m_bus || paths.empty())
        return;
    std::vector<std::string> uris;
    for (const std::string& path : paths)
        uris.push_back(FolderModel::resolve(path));
    base::dbus::Message call = m_bus->newMethodCall(kFreedesktopServiceName, "/org/freedesktop/FileManager1",
                                                    kFreedesktopServiceName, "ShowFolders");
    call.append(uris, std::string());
    m_folderCalls.track([this, &call](std::function<void()> finished) {
        return m_bus->callAsync(call, [this, finished](const base::dbus::Reply& reply) {
            finished();
            if (reply.isError())
                reportFoldersNotOpened(reply.error());
        });
    });
}

void Service::reportFoldersNotOpened(const base::dbus::Error& error)
{
    // No installed package provides the browser's activatable name.
    const bool noBrowser = error.name == "org.freedesktop.DBus.Error.ServiceUnknown"
            || error.name == "org.freedesktop.DBus.Error.NameHasNoOwner";
    m_notifications.post(m_app.applicationId(), "folder", tr("Cannot Open Folder"),
                         noBrowser ? tr("Install the Files app to open folders.")
                                   : tr("Files could not open the folder."),
                         5000);
}

void Service::showProperties(const FileItemList& items)
{
    m_dialogs->properties(items, nullptr);
}

void Service::showOpenWith(const std::string& url)
{
    m_dialogs->openWith(url, nullptr);
}

void Service::confirmDelete(const std::vector<std::string>& urls)
{
    m_dialogs->confirmDelete(urls, nullptr);
}

void Service::confirmEmptyTrash()
{
    m_dialogs->confirmEmptyTrash(nullptr);
}

void Service::confirmLaunch(const std::string& path)
{
    m_dialogs->confirmLaunch(path, nullptr);
}

void Service::notify(const std::string& message)
{
    if (!message.empty())
        m_notifications.post(m_app.applicationId(), "drive-removable-media", {}, message, 5000);
}

bool Service::isIdle() const
{
    return !(m_preview && m_preview->isVisible()) && !(m_chooser && m_chooser->hasDialogs()) && m_dialogs->isEmpty()
            && OperationsClient::instance().activeTaskCount() == 0;
}

void Service::scheduleIdleCheck()
{
    if (m_idleCheckScheduled)
        return;
    m_idleCheckScheduled = true;
    base::EventLoop::current()->post([this, alive = m_alive] {
        if (!*alive)
            return;
        m_idleCheckScheduled = false;
        quitIfIdle();
    });
}

void Service::quitIfIdle()
{
    if (!isIdle() || m_quitPending)
        return;

    // The session's resident daemon owns the desktop and stays for the
    // session; only a bus-activated instance ends when its work is done.
    if (m_daemon) {
        scheduleHeapTrim();
        return;
    }

    unregisterServices();
    m_quitPending = true;
    base::EventLoop::current()->post([this, alive = m_alive] {
        if (!*alive)
            return;
        m_quitPending = false;
        if (isIdle()) {
            m_app.quit(m_exitCode);
            return;
        }
        registerServices();
    });
}

void Service::scheduleHeapTrim()
{
    m_heapTrim.start();
}

} // namespace fm
