// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Requirement 6.6: with the Files browser absent, file presentation still
// provides the system file chooser, the file previews and the desktop file
// surface. The resident process's composition (fm::Service) runs here on a
// private session bus that has no service directory, so nothing can provide
// org.freedesktop.FileManager1; this suite links only this component's
// libraries, which tests/CMakeLists.txt checks when it configures.

#include "TestUtil.h"

#include "app/Service.h"
#include "core/Config.h"
#include "desktop/DesktopSurface.h"
#include "desktop/DesktopWindow.h"
#include "model/FolderModel.h"

#include "base/DBus.h"
#include "base/I18n.h"
#include "base/JSON.h"
#include "base/URL.h"
#include "ui/Application.h"
#include "ui/Window.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace tilanux;
namespace dbus = tilanux::base::dbus;
using fmtest::runUntil;
using fmtest::TemporaryDir;
using tilanux::i18n::tr;

namespace {

ui::Application* s_app = nullptr;

constexpr const char* kBrowserName = "org.freedesktop.FileManager1";
constexpr const char* kChooserName = "org.tilanux.FileChooser";
constexpr const char* kPreviewName = "org.tilanux.FilePreview";
constexpr const char* kNotificationsName = "org.freedesktop.Notifications";

struct Notification
{
    std::string application;
    std::string icon;
    std::string summary;
    std::string body;
};

size_t shownWindows()
{
    return size_t(std::count_if(s_app->windows().begin(), s_app->windows().end(),
                                [](const ui::Window* window) { return !window->isHidden(); }));
}

// The service runs on this thread's loop, so calls to it wait by running the
// loop rather than blocking it.
std::optional<dbus::Reply> callAndWait(dbus::Connection& client, const dbus::Message& message)
{
    std::optional<dbus::Reply> reply;
    const dbus::PendingCall pending
            = client.callAsync(message, [&reply](const dbus::Reply& answer) { reply = answer; });
    runUntil(s_app->loop(), [&reply] { return reply.has_value(); });
    return reply;
}

// The bus driver answers on its own, so these calls may block.
dbus::Reply askBus(dbus::Connection& client, const std::string& method, const std::string& name)
{
    dbus::Message message
            = client.newMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", method);
    message.append(name);
    return client.call(message, std::chrono::seconds(5));
}

class WithoutBrowserTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        m_client = dbus::Connection::open(dbus::Connection::Bus::Session, &s_app->loop());
        ASSERT_TRUE(m_client);
        // The precondition: no browser runs and none can be started.
        bool owned = true;
        ASSERT_TRUE(askBus(*m_client, "NameHasOwner", kBrowserName).read(owned));
        ASSERT_FALSE(owned);
        const dbus::Reply activatable = m_client->call(
                m_client->newMethodCall("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus",
                                        "ListActivatableNames"),
                std::chrono::seconds(5));
        std::vector<std::string> names;
        ASSERT_TRUE(activatable.read(names));
        ASSERT_EQ(std::find(names.begin(), names.end(), kBrowserName), names.end());

        // A notification server of the test's own, to see what the user is told.
        ASSERT_TRUE(m_client->requestName(kNotificationsName));
        m_notificationServer = std::make_unique<dbus::Object>(m_client.get(), "/org/freedesktop/Notifications",
                                                              kNotificationsName);
        m_notificationServer->addMethod(
                "Notify", [this](const std::string& application, uint32_t, const std::string& icon,
                                 const std::string& summary, const std::string& body, const std::vector<std::string>&,
                                 const dbus::VariantMap&, int32_t) {
                    m_notifications.push_back({application, icon, summary, body});
                    return uint32_t(m_notifications.size());
                });
        ASSERT_TRUE(m_notificationServer->publish());

        m_service = std::make_unique<fm::Service>(*s_app, true, false);
        ASSERT_TRUE(m_service->registerServices());
    }

    void TearDown() override
    {
        m_service.reset();
        m_notificationServer.reset();
        if (m_client)
            m_client->releaseName(kNotificationsName);
    }

    dbus::Message call(const std::string& service, const std::string& path, const std::string& method) const
    {
        return m_client->newMethodCall(service, path, service, method);
    }

    // A desktop shown in an ordinary window, listing `folder`.
    fm::DesktopWindow* showDesktopOn(const std::string& folder, int items)
    {
        m_service->desktop().showWindow();
        fm::DesktopWindow* desktop = m_service->desktop().window();
        if (!desktop)
            return nullptr;
        // No display service runs here, so the desktop takes the output's
        // default size once it knows that.
        if (!runUntil(s_app->loop(), [desktop] { return !desktop->window()->isHidden(); }))
            return nullptr;
        fm::FolderModel& model = desktop->model();
        model.setUrl(base::url::fromLocalFile(folder));
        if (!runUntil(s_app->loop(), [&model, items] {
                return model.status() == fm::FolderModel::Status::Ready && model.count() == items;
            }))
            return nullptr;
        return desktop;
    }

    std::unique_ptr<dbus::Connection> m_client;
    std::unique_ptr<dbus::Object> m_notificationServer;
    std::vector<Notification> m_notifications;
    std::unique_ptr<fm::Service> m_service;
};

// The chooser's and the preview's names belong to file presentation, and the
// chooser answers a request from the portal's side of the bus.
TEST_F(WithoutBrowserTest, TheFileChooserAnswersARequest)
{
    const std::string presentation = s_app->sessionBus()->uniqueName();
    for (const char* name : {kChooserName, kPreviewName}) {
        std::string owner;
        EXPECT_TRUE(askBus(*m_client, "GetNameOwner", name).read(owner)) << name;
        EXPECT_EQ(owner, presentation) << name;
    }

    TemporaryDir directory;
    ASSERT_TRUE(fmtest::writeFile(directory.filePath("report.txt")));
    base::json::Value request = *base::json::Value::parse(R"({"mode":"OpenFile"})");
    request.insert("current_folder", directory.path());
    const size_t windowsBefore = shownWindows();

    dbus::Message open = call(kChooserName, "/org/tilanux/FileChooser", "Open");
    open.append(std::string("files-absent"), request.serialize());
    std::optional<dbus::Reply> result;
    const dbus::PendingCall pending
            = m_client->callAsync(open, [&result](const dbus::Reply& reply) { result = reply; });
    ASSERT_TRUE(runUntil(s_app->loop(), [windowsBefore] { return shownWindows() > windowsBefore; }));
    EXPECT_FALSE(result.has_value());

    // The portal closes the dialog; the pending Open is answered as cancelled.
    dbus::Message close = call(kChooserName, "/org/tilanux/FileChooser", "Close");
    close.append(std::string("files-absent"));
    const std::optional<dbus::Reply> closed = callAndWait(*m_client, close);
    ASSERT_TRUE(closed.has_value());
    EXPECT_FALSE(closed->isError()) << closed->error().message;
    ASSERT_TRUE(runUntil(s_app->loop(), [&result] { return result.has_value(); }));
    std::string text;
    ASSERT_TRUE(result->read(text)) << result->error().name;
    const std::optional<base::json::Value> answer = base::json::Value::parse(text);
    ASSERT_TRUE(answer && answer->isObject());
    EXPECT_EQ((*answer)["response"].toInt(), 1);
    EXPECT_TRUE(runUntil(s_app->loop(), [windowsBefore] { return shownWindows() == windowsBefore; }));

    // A request the chooser cannot serve is refused over the bus.
    dbus::Message invalid = call(kChooserName, "/org/tilanux/FileChooser", "Open");
    invalid.append(std::string("files-absent-invalid"), std::string(R"({"mode":"Delete"})"));
    const std::optional<dbus::Reply> refused = callAndWait(*m_client, invalid);
    ASSERT_TRUE(refused.has_value());
    EXPECT_EQ(refused->error().name, "org.freedesktop.DBus.Error.InvalidArgs");
}

// Quick Look opens a file handed to it over the bus and closes again.
TEST_F(WithoutBrowserTest, ThePreviewShowsAFile)
{
    TemporaryDir directory;
    const std::string file = directory.filePath("notes.txt");
    ASSERT_TRUE(fmtest::writeFile(file, "Plain words.\n"));
    const size_t windowsBefore = shownWindows();

    dbus::Message open = call(kPreviewName, "/org/tilanux/FilePreview", "Open");
    open.append(std::vector<std::string> {base::url::fromLocalFile(file)});
    const std::optional<dbus::Reply> opened = callAndWait(*m_client, open);
    ASSERT_TRUE(opened.has_value());
    EXPECT_FALSE(opened->isError()) << opened->error().message;

    const auto visible = [this] {
        const std::optional<dbus::Reply> reply
                = callAndWait(*m_client, call(kPreviewName, "/org/tilanux/FilePreview", "IsVisible"));
        bool shown = false;
        return reply && reply->read(shown) && shown;
    };
    EXPECT_TRUE(visible());
    EXPECT_TRUE(runUntil(s_app->loop(), [windowsBefore] { return shownWindows() > windowsBefore; }));

    dbus::Message toggle = call(kPreviewName, "/org/tilanux/FilePreview", "Toggle");
    toggle.append(std::string("files-absent"), std::string("{}"));
    const std::optional<dbus::Reply> toggled = callAndWait(*m_client, toggle);
    ASSERT_TRUE(toggled.has_value());
    EXPECT_FALSE(toggled->isError()) << toggled->error().message;
    EXPECT_FALSE(visible());
}

// The desktop maps and lists its folder.
TEST_F(WithoutBrowserTest, TheDesktopSurfaceMaps)
{
    TemporaryDir directory;
    ASSERT_TRUE(fmtest::writeFile(directory.filePath("notes.txt")));
    std::filesystem::create_directory(directory.filePath("Projects"));
    fm::DesktopWindow* desktop = showDesktopOn(directory.path(), 2);
    ASSERT_NE(desktop, nullptr);
    EXPECT_GE(desktop->model().rowForUrl(base::url::fromLocalFile(directory.filePath("Projects"))), 0);
    EXPECT_GE(desktop->model().rowForUrl(base::url::fromLocalFile(directory.filePath("notes.txt"))), 0);
}

// Opening a folder from the desktop is the browser's job. Without one the
// desktop stays as it was and the user is told what to install.
TEST_F(WithoutBrowserTest, OpeningAFolderFromTheDesktopSaysTheBrowserIsMissing)
{
    TemporaryDir directory;
    std::filesystem::create_directory(directory.filePath("Projects"));
    fm::DesktopWindow* desktop = showDesktopOn(directory.path(), 1);
    ASSERT_NE(desktop, nullptr);
    fm::FolderModel& model = desktop->model();
    const std::string folderUrl = model.url();
    model.setSelected(model.rowForUrl(base::url::fromLocalFile(directory.filePath("Projects"))));
    ASSERT_EQ(model.selectionCount(), 1);

    model.openSelected();
    ASSERT_TRUE(runUntil(s_app->loop(), [this] { return !m_notifications.empty(); }));
    ASSERT_EQ(m_notifications.size(), 1u);
    const Notification& told = m_notifications.front();
    EXPECT_EQ(told.application, s_app->applicationId());
    EXPECT_EQ(told.icon, "folder");
    EXPECT_EQ(told.summary, tr("Cannot Open Folder"));
    EXPECT_EQ(told.body, tr("Install the Files app to open folders."));

    // The desktop neither navigated nor went away.
    EXPECT_FALSE(desktop->window()->isHidden());
    EXPECT_EQ(model.url(), folderUrl);
    EXPECT_EQ(model.count(), 1);
}

// With a browser on the bus, the same open reaches it and nothing is reported:
// the message above is about the browser's absence, not every open.
TEST_F(WithoutBrowserTest, OpeningAFolderReachesABrowserWhenOneRuns)
{
    TemporaryDir directory;
    std::filesystem::create_directory(directory.filePath("Projects"));
    fm::DesktopWindow* desktop = showDesktopOn(directory.path(), 1);
    ASSERT_NE(desktop, nullptr);

    ASSERT_TRUE(m_client->requestName(kBrowserName));
    std::vector<std::string> shown;
    {
        dbus::Object browser(m_client.get(), "/org/freedesktop/FileManager1", kBrowserName);
        browser.addMethod("ShowFolders", [&shown](const std::vector<std::string>& uris, const std::string&) {
            shown.insert(shown.end(), uris.begin(), uris.end());
        });
        ASSERT_TRUE(browser.publish());

        fm::FolderModel& model = desktop->model();
        model.setSelected(model.rowForUrl(base::url::fromLocalFile(directory.filePath("Projects"))));
        model.openSelected();
        ASSERT_TRUE(runUntil(s_app->loop(), [&shown] { return !shown.empty(); }));

        // The bus keeps each connection's messages in order: once this
        // round trip returns, the browser's reply has been handled and any
        // notification it caused has reached the server above.
        ASSERT_TRUE(callAndWait(*m_client, call(kPreviewName, "/org/tilanux/FilePreview", "IsVisible")).has_value());
    }
    m_client->releaseName(kBrowserName);

    ASSERT_EQ(shown.size(), 1u);
    EXPECT_TRUE(shown.front().ends_with("/Projects")) << shown.front();
    EXPECT_TRUE(m_notifications.empty());
}

} // namespace

int main(int argc, char** argv)
{
    ::testing::InitGoogleTest(&argc, argv);
    // Nothing a test changes reaches the user's settings.
    TemporaryDir config;
    fm::setSettingsFile(config.filePath("file-presentation.conf"));
    // The services under test take their names on the private session bus.
    ui::Application::setHeadlessSessionBus(true);
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    s_app = &app;
    return RUN_ALL_TESTS();
}
