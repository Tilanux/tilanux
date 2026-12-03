// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "backends/flatpakworker.h"
#include "catalog/catalog.h"
#include "operations/operationmanager.h"
#include "base/async_guard.h"
#include "base/dbus.h"
#include "base/signal.h"
#include "base/timer.h"
#include "ui/dialog_window.h"
#include "ui/window.h"

namespace store {

namespace ui = tilanux::ui;

class StoreSidebar;
class DiscoverPage;
class CategoryPage;
class InstalledPage;
class UpdatesPage;
class DownloadsPage;
class SourcesPage;
class AppDetailsPage;
class SideloadPage;

// The package source a details page chose for a record: the native
// repository, or one of the Flatpak remotes that carries it.
struct SourceChoice
{
    enum class Kind {
        // What the store itself would choose: the native package where a
        // repository carries it, the Flatpak otherwise.
        Default,
        Native,
        Flatpak,
    };
    Kind kind = Kind::Default;
    // The index into the record's flatpaks, for a Flatpak choice.
    size_t flatpak = 0;
};

// The App Store window: a sidebar of sections, a header that carries the
// search field, and the pages the sections and the search answer with.
class StoreWindow
{
public:
    StoreWindow();
    ~StoreWindow();

    ui::Window* window() const { return m_window.get(); }

    // A package file the desktop handed over: .deb, .flatpak, .flatpakref
    // or .flatpakrepo, opened for inspection and, after the user's
    // confirmation, installation.
    void openFiles(const std::vector<std::string>& paths);
    // Shows a record's page; the lists call this and the details page
    // links back.
    void showRecord(const std::string& recordId);
    // Shows one of the sidebar's pages.
    void showSection(const std::string& section);

    Catalog& catalog() { return *m_catalog; }
    OperationManager& operations() { return *m_operations; }
    FlatpakWorker& flatpak() { return *m_flatpak; }

    void search(const std::string& terms);

    // The action of a record's button: Install from its best source, Open
    // the installed application, or Update what is behind. The choice of
    // the native source resolves the real candidate through APT.
    void primaryAction(const std::string& recordId);
    // The same install, from the source a details page chose explicitly.
    // A choice already made never changes a task that has begun: the
    // task's ids were fixed when it was queued.
    void installFrom(const std::string& recordId, const SourceChoice& choice);
    // Removes a record's installation, after the confirmation dialog that
    // says what the removal would take with it.
    void removeRecord(const std::string& recordId);
    // The same removal, of the variant a details page chose explicitly.
    void removeFrom(const std::string& recordId, const SourceChoice& choice);

private:
    class Root;
    // One native removal in preparation: the dialog the user is looking
    // at, and the simulation that is telling it what the removal would
    // take. The window holds the checks; a dialog the user dismissed
    // before the simulation answered ends its check quietly.
    struct RemovalCheck
    {
        std::shared_ptr<tilanux::packagekit::Operation> simulation;
        std::shared_ptr<std::vector<std::string>> taken;
        ui::ConfirmDialog* dialog = nullptr;
        // The user answered the dialog before the simulation answered.
        bool dialogAnswered = false;
        // The user accepted the removal before the simulation answered.
        bool dialogAccepted = false;
        std::string recordId;
        std::shared_ptr<const AppRecord> record;
    };

    void buildPages();
    // A task's ending in the session's notification centre.
    void notifyFinished(const OperationManager::Task& task);

    std::unique_ptr<ui::Window> m_window;
    std::unique_ptr<FlatpakWorker> m_flatpak;
    std::unique_ptr<Catalog> m_catalog;
    std::unique_ptr<OperationManager> m_operations;
    std::vector<std::shared_ptr<RemovalCheck>> m_removalChecks;
    Root* m_root = nullptr;
    StoreSidebar* m_sidebar = nullptr;
    DiscoverPage* m_discover = nullptr;
    CategoryPage* m_category = nullptr;
    InstalledPage* m_installed = nullptr;
    UpdatesPage* m_updates = nullptr;
    DownloadsPage* m_downloads = nullptr;
    SourcesPage* m_sources = nullptr;
    AppDetailsPage* m_details = nullptr;
    SideloadPage* m_sideload = nullptr;
    std::string m_currentSection;
    std::string m_searchTerms;
    std::vector<tilanux::base::Subscription> m_subscriptions;
    // The search field's pause; one per window, never shared.
    tilanux::base::Timer m_searchTimer;
    // The notification the next one replaces; 0 replaces nothing. The call
    // on its way dies with the window, before its answer could arrive.
    uint32_t m_notificationId = 0;
    tilanux::base::dbus::PendingCall m_notificationCall;
    // Expires in the destructor, before the pages, the operations and the
    // catalog go: every asynchronous answer the window started checks it.
    AsyncGuard m_asyncGuard;
};

} // namespace store
