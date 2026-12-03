// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include <gtest/gtest.h>

#include <flatpak.h>
#include <glib.h>

#include <sys/wait.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "backends/flatpakworker.h"
#include "catalog/catalog.h"
#include "operations/operationmanager.h"
#include "ui/application.h"
#include "ui/test_driver.h"

using namespace store;
using tilanux::ui::TestDriver;

// The real-backend integration tests. They talk to the real PackageKit of
// the machine they run on, over its real system bus, and -- where the
// machine's Flathub is configured and its network reaches it -- to the real
// Flathub. The CI runs them in a disposable system built for exactly this;
// nothing here mocks a backend, so what passes here passed against the real
// one. They are labelled `integration` and skipped, not weakened, where a
// service is genuinely not there.
//
// Every asynchronous answer here is recorded the moment it arrives, whether
// it succeeded, failed, was refused or was cancelled: a request that ends
// in an error has ended, and hiding that behind an unanswered flag would
// turn a real backend's refusal into a misleading timeout. The success or
// failure itself is asserted separately, with the backend's own reason.
//
// The installed state of the Flatpak side is verified through libflatpak's
// own queries -- the exact ref, its installation scope, its origin and its
// commit -- not through the store's own lists, which are what the tests
// exercise; a store that reported Done would not prove Flatpak holds the
// ref. PackageKit's side is verified the same way, through the package
// system itself.

namespace {

bool ended(OperationManager& operations, uint64_t id)
{
    return TestDriver::waitFor(
            [&] {
                const OperationManager::Task* task = operations.task(id);
                return task && task->state != OperationManager::Task::State::Queued
                        && task->state != OperationManager::Task::State::Running;
            },
            std::chrono::milliseconds(300000));
}

// Whether the machine this runs on has PackageKit answering on its system
// bus: a resolve of a package every Debian system carries.
bool packageKitAvailable()
{
    std::atomic<bool> answered{false};
    std::atomic<bool> ok{false};
    tilanux::packagekit::Catalog catalog(tilanux::base::dbus::Connection::system());
    catalog.resolve({"bash"}, tilanux::packagekit::filter::installed,
                    [&](const std::vector<tilanux::packagekit::Package>& packages,
                        const tilanux::packagekit::Transaction::Result& result) {
                        ok = !result.error.empty() || !packages.empty();
                        answered = true;
                    });
    TestDriver::waitFor([&] { return answered.load(); }, std::chrono::milliseconds(15000));
    return answered.load() && ok.load();
}

// The path of a real, signed Debian package file this test can install:
// an apt-get download of a small one, into the working directory --
// resolved to its absolute path, the form the daemon's own local-file
// interface demands and every real caller (a file manager opening a
// downloaded file) supplies; a relative name is a caller's error the
// backend reports as such, not a package to inspect.
std::string downloadDebianPackage(const char* name)
{
    if (system((std::string("apt-get download ") + name + " >/dev/null 2>&1").c_str()) != 0)
        return {};
    FILE* listing = popen((std::string("ls ") + name + "_*.deb 2>/dev/null | head -1").c_str(), "r");
    if (!listing)
        return {};
    std::string found;
    char line[512];
    if (fgets(line, sizeof(line), listing))
        found = line;
    pclose(listing);
    while (!found.empty() && (found.back() == '\n' || found.back() == '\r'))
        found.pop_back();
    if (found.empty())
        return {};
    char* resolved = realpath(found.c_str(), nullptr);
    if (!resolved)
        return {};
    std::string absolute(resolved);
    free(resolved);
    return absolute;
}

// Resolves the installed package id of a name, over the real bus.
std::string installedId(const std::string& name)
{
    std::atomic<bool> answered{false};
    std::string id;
    tilanux::packagekit::Catalog catalog(tilanux::base::dbus::Connection::system());
    catalog.resolve({name}, tilanux::packagekit::filter::installed,
                    [&](const std::vector<tilanux::packagekit::Package>& packages,
                        const tilanux::packagekit::Transaction::Result&) {
                        for (const tilanux::packagekit::Package& package : packages)
                            if (package.name() == name)
                                id = package.id;
                        answered = true;
                    });
    TestDriver::waitFor([&] { return answered.load(); }, std::chrono::milliseconds(30000));
    return id;
}

// libflatpak's own answer to what one installation holds: the authoritative
// inspection, independent of every list the store builds from it. The
// commit is the deployed one, the origin the remote the daemon recorded.
struct InstalledRef
{
    bool present = false;
    std::string origin;
    std::string commit;
};

InstalledRef installedRef(const std::string& refText, bool system)
{
    InstalledRef answer;
    g_autoptr(GError) openError = nullptr;
    FlatpakInstallation* installation = system
            ? flatpak_installation_new_system(nullptr, &openError)
            : flatpak_installation_new_user(nullptr, &openError);
    if (!installation)
        return answer;
    g_autoptr(GError) parseError = nullptr;
    FlatpakRef* parsed = flatpak_ref_parse(refText.c_str(), &parseError);
    if (!parsed) {
        g_object_unref(installation);
        return answer;
    }
    FlatpakInstalledRef* installed = flatpak_installation_get_installed_ref(
            installation, flatpak_ref_get_kind(parsed), flatpak_ref_get_name(parsed),
            flatpak_ref_get_arch(parsed), flatpak_ref_get_branch(parsed), nullptr, nullptr);
    if (installed) {
        answer.present = true;
        const char* origin = flatpak_installed_ref_get_origin(installed);
        if (origin)
            answer.origin = origin;
        const char* commit = flatpak_ref_get_commit(FLATPAK_REF(installed));
        if (commit)
            answer.commit = commit;
        g_object_unref(installed);
    }
    g_object_unref(parsed);
    g_object_unref(installation);
    return answer;
}

// The runtime an installed application declares, from its own deployed
// metadata -- the dependency the installation was expected to resolve.
// Flatpak metadata keys are lowercase (runtime=, not Runtime=, the
// format's own man page), and a GKeyFile lookup is case-sensitive.
std::string installedRuntime(const std::string& appRef, bool system)
{
    std::string runtime;
    g_autoptr(GError) openError = nullptr;
    FlatpakInstallation* installation = system
            ? flatpak_installation_new_system(nullptr, &openError)
            : flatpak_installation_new_user(nullptr, &openError);
    if (!installation)
        return runtime;
    g_autoptr(GError) parseError = nullptr;
    FlatpakRef* parsed = flatpak_ref_parse(appRef.c_str(), &parseError);
    if (!parsed) {
        g_object_unref(installation);
        return runtime;
    }
    FlatpakInstalledRef* installed = flatpak_installation_get_installed_ref(
            installation, flatpak_ref_get_kind(parsed), flatpak_ref_get_name(parsed),
            flatpak_ref_get_arch(parsed), flatpak_ref_get_branch(parsed), nullptr, nullptr);
    if (installed) {
        g_autoptr(GError) metadataError = nullptr;
        g_autoptr(GBytes) bytes = flatpak_installed_ref_load_metadata(installed, nullptr, &metadataError);
        if (bytes) {
            g_autoptr(GKeyFile) metadata = g_key_file_new();
            gsize length = 0;
            const gchar* data = static_cast<const gchar*>(g_bytes_get_data(bytes, &length));
            if (g_key_file_load_from_data(metadata, data, length, G_KEY_FILE_NONE, nullptr)) {
                gchar* value = g_key_file_get_string(metadata, "Application", "runtime", nullptr);
                if (value) {
                    runtime = value;
                    g_free(value);
                }
            }
        }
        g_object_unref(installed);
    }
    g_object_unref(parsed);
    g_object_unref(installation);
    return runtime;
}

// libflatpak's own answer for a remote ref: the latest commit the remote
// carries, from the remote's summary, in a named installation -- the same
// query the worker's update check makes, not a parse of the CLI's
// human-readable words. The installation is chosen explicitly: a lookup
// without its scope answers from whichever installation the tool would
// pick, and what that finds or misses says nothing about the remote. A
// refusal arrives as the API's own words; an empty commit from a ref the
// remote answered for is the remote's answer, not a failure to ask.
struct RemoteRefAnswer
{
    bool present = false;
    std::string commit;
    std::string diagnosis;
};

RemoteRefAnswer remoteLatestCommit(const std::string& refText, bool system)
{
    RemoteRefAnswer answer;
    g_autoptr(GError) openError = nullptr;
    FlatpakInstallation* installation = system
            ? flatpak_installation_new_system(nullptr, &openError)
            : flatpak_installation_new_user(nullptr, &openError);
    if (!installation) {
        answer.diagnosis = openError && openError->message
                ? std::string("the installation would not open: ") + openError->message
                : "the installation would not open";
        return answer;
    }
    g_autoptr(GError) parseError = nullptr;
    FlatpakRef* parsed = flatpak_ref_parse(refText.c_str(), &parseError);
    if (!parsed) {
        answer.diagnosis = parseError && parseError->message
                ? std::string("the ref would not parse: ") + parseError->message
                : "the ref would not parse";
        g_object_unref(installation);
        return answer;
    }
    g_autoptr(GError) fetchError = nullptr;
    FlatpakRemoteRef* remote = flatpak_installation_fetch_remote_ref_sync(
            installation, "flathub", flatpak_ref_get_kind(parsed), flatpak_ref_get_name(parsed),
            flatpak_ref_get_arch(parsed), flatpak_ref_get_branch(parsed), nullptr, &fetchError);
    if (remote) {
        answer.present = true;
        const char* commit = flatpak_ref_get_commit(FLATPAK_REF(remote));
        if (commit)
            answer.commit = commit;
        g_object_unref(remote);
    } else {
        answer.diagnosis = fetchError && fetchError->message
                ? std::string("flathub would not answer for the ref: ") + fetchError->message
                : "flathub would not answer for the ref";
    }
    g_object_unref(parsed);
    g_object_unref(installation);
    return answer;
}

// An older commit of a ref, from the remote's own history: the CLI's
// --log walks the commit graph, the one query libflatpak publishes no
// API for. The installation is named explicitly and the CLI's whole
// output is kept: a history that answers without a second commit is one
// commit deep, while a CLI that never answered says so in its own
// words -- those two are not the same empty.
struct CommitHistoryAnswer
{
    bool answered = false;
    std::string older;
    std::string diagnosis;
};

CommitHistoryAnswer remoteOlderCommit(const std::string& ref, bool system)
{
    CommitHistoryAnswer answer;
    const std::string scope = system ? "--system" : "--user";
    FILE* stream = popen(
            ("flatpak " + scope + " remote-info --log flathub " + ref + " 2>&1").c_str(), "r");
    if (!stream) {
        answer.diagnosis = "the history query would not start";
        return answer;
    }
    std::vector<std::string> commits;
    std::string output;
    char line[512];
    while (fgets(line, sizeof(line), stream)) {
        output += line;
        const std::string text = line;
        const size_t at = text.find("Commit:");
        if (at == std::string::npos)
            continue;
        std::string commit = text.substr(at + strlen("Commit:"));
        while (!commit.empty() && (commit.front() == ' ' || commit.front() == '\t'))
            commit.erase(commit.begin());
        while (!commit.empty()
               && (commit.back() == '\n' || commit.back() == '\r' || commit.back() == ' '))
            commit.pop_back();
        if (!commit.empty())
            commits.push_back(commit);
    }
    const int status = pclose(stream);
    if (!commits.empty()) {
        answer.answered = true;
        if (commits.size() > 1)
            answer.older = commits[1];
    } else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        answer.diagnosis = output;
    } else {
        answer.diagnosis = "the history answered without a single commit: " + output;
    }
    return answer;
}

// Whether the machine's Flathub is configured, and the network reaches it.
bool flathubConfigured(FlatpakWorker& flatpak)
{
    std::atomic<bool> answered{false};
    std::atomic<bool> configured{false};
    flatpak.listRemotes([&](const std::vector<SoftwareSource>& sources, const std::string&) {
        for (const SoftwareSource& source : sources)
            configured = configured
                    || source.detail.find("dl.flathub.org") != std::string::npos;
        answered = true;
    });
    TestDriver::waitFor([&] { return answered.load(); }, std::chrono::milliseconds(30000));
    return configured.load();
}

// The store's own installed list, as the installed page reads it.
std::vector<FlatpakRefData> installedList(FlatpakWorker& flatpak)
{
    std::atomic<bool> answered{false};
    std::vector<FlatpakRefData> installed;
    flatpak.listInstalled([&](const std::vector<FlatpakRefData>& refs, const std::string&) {
        installed = refs;
        answered = true;
    });
    TestDriver::waitFor([&] { return answered.load(); }, std::chrono::milliseconds(30000));
    return installed;
}

// Takes a ref away from an installation through the store's own worker, so
// a leftover of an earlier run cannot color this one's answers.
void removeIfPresent(FlatpakWorker& flatpak, const std::string& ref, bool system)
{
    if (!installedRef(ref, system).present)
        return;
    std::atomic<bool> removed{false};
    std::string error;
    flatpak.uninstall(ref, system, [&](const std::string& failure) {
        error = failure;
        removed = true;
    });
    ASSERT_TRUE(TestDriver::waitFor([&] { return removed.load(); }, std::chrono::milliseconds(180000)))
            << "a leftover " << ref << " could not be removed";
    ASSERT_TRUE(error.empty()) << "removing a leftover " << ref << " failed: " << error;
}

} // namespace

// The native catalog answers through the real PackageKit: a package every
// Debian system carries is found installed, with its version.
TEST(StoreIntegration, PackageKitResolvesTheSystemOwn)
{
    if (!packageKitAvailable())
        GTEST_SKIP() << "no PackageKit on this machine's system bus";

    std::atomic<bool> answered{false};
    std::atomic<bool> found{false};
    std::atomic<bool> succeeded{false};
    std::string error;
    tilanux::packagekit::Catalog catalog(tilanux::base::dbus::Connection::system());
    catalog.resolve({"bash"}, tilanux::packagekit::filter::installed,
                    [&](const std::vector<tilanux::packagekit::Package>& packages,
                        const tilanux::packagekit::Transaction::Result& result) {
                        for (const tilanux::packagekit::Package& package : packages)
                            found = found || (package.name() == "bash" && !package.version().empty());
                        succeeded = result.success;
                        error = result.error;
                        answered = true;
                    });
    ASSERT_TRUE(TestDriver::waitFor([&] { return answered.load(); },
                                    std::chrono::milliseconds(30000)))
            << "the resolve never answered";
    ASSERT_TRUE(succeeded.load()) << "the real PackageKit refused the resolve: " << error;
    EXPECT_TRUE(found.load());
}

// A real, signed local .deb: inspected without running anything from it,
// simulated without changing anything, installed through PackageKit,
// verified by the package system itself, and removed again -- the whole
// local-file path against the real backend.
TEST(StoreIntegration, LocalDebianPackageInspectsInstallsAndRemoves)
{
    if (!packageKitAvailable())
        GTEST_SKIP() << "no PackageKit on this machine's system bus";

    const std::string path = downloadDebianPackage("sl");
    ASSERT_FALSE(path.empty()) << "could not download a real Debian package";

    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());
    tilanux::packagekit::Catalog& packageKit = catalog->packageKit().catalog();

    // The inspection: the file's own details first. The answer is recorded
    // however it ends; the refusal of a real backend is an answer, and its
    // own words are the assertion's.
    std::atomic<bool> detailsAnswered{false};
    std::atomic<bool> detailsSucceeded{false};
    std::string detailsError;
    std::string inspectedName;
    packageKit.localDetails({path},
                            [&](const std::vector<tilanux::packagekit::Details>& details,
                                const tilanux::packagekit::Transaction::Result& result) {
                                if (!details.empty()) {
                                    const size_t first = details.front().id.find(';');
                                    inspectedName = first == std::string::npos
                                            ? details.front().id
                                            : details.front().id.substr(0, first);
                                }
                                detailsSucceeded = result.success;
                                detailsError = result.error;
                                detailsAnswered = true;
                            });
    ASSERT_TRUE(TestDriver::waitFor([&] { return detailsAnswered.load(); },
                                    std::chrono::milliseconds(60000)))
            << "the local package's details never answered";
    ASSERT_TRUE(detailsSucceeded.load()) << "the real backend refused the inspection: " << detailsError;
    ASSERT_EQ(inspectedName, "sl");

    // The simulation of the installation: the plan answers, and the
    // system keeps everything it had -- the package is not installed
    // afterwards, in the package system's own words.
    auto simulation = std::make_unique<tilanux::packagekit::Operation>();
    std::atomic<bool> simulated{false};
    std::atomic<bool> simulationSucceeded{false};
    std::string simulationError;
    std::atomic<bool> wouldInstall{false};
    simulation->onPackages = [&](const std::vector<tilanux::packagekit::Package>& packages) {
        for (const tilanux::packagekit::Package& package : packages)
            wouldInstall = wouldInstall || package.name() == "sl";
    };
    simulation->onFinished = [&](const tilanux::packagekit::Operation::Result& result) {
        simulationSucceeded = result.success || result.cancelled;
        simulationError = result.error;
        simulated = true;
    };
    simulation->simulateInstallFiles({path});
    ASSERT_TRUE(TestDriver::waitFor([&] { return simulated.load(); },
                                    std::chrono::milliseconds(60000)))
            << "the installation simulation never answered";
    ASSERT_TRUE(simulationSucceeded.load()) << "the real backend refused the simulation: " << simulationError;
    EXPECT_TRUE(wouldInstall.load()) << "the simulation did not plan the package";
    EXPECT_TRUE(installedId("sl").empty()) << "the simulation installed the package";

    // The installation itself, as the store runs it.
    OperationManager::Task install;
    install.kind = OperationManager::Kind::InstallLocalDeb;
    install.recordId = "file:" + path;
    install.name = "sl";
    install.path = path;
    const uint64_t installed = operations->enqueue(std::move(install));
    ASSERT_TRUE(ended(*operations, installed));
    const OperationManager::Task* installedTask = operations->task(installed);
    ASSERT_TRUE(installedTask);
    ASSERT_EQ(installedTask->state, OperationManager::Task::State::Done)
            << "the installation failed: " << installedTask->status;

    // The package system itself says it is installed.
    ASSERT_FALSE(installedId("sl").empty()) << "the package system does not hold the installed package";

    // The removal, and the package system's own answer to it.
    const std::string id = installedId("sl");
    ASSERT_FALSE(id.empty());
    OperationManager::Task remove;
    remove.kind = OperationManager::Kind::RemoveNative;
    remove.recordId = "file:" + path;
    remove.name = "sl";
    remove.ids = {id};
    const uint64_t removed = operations->enqueue(std::move(remove));
    ASSERT_TRUE(ended(*operations, removed));
    const OperationManager::Task* removedTask = operations->task(removed);
    ASSERT_TRUE(removedTask);
    EXPECT_EQ(removedTask->state, OperationManager::Task::State::Done)
            << "the removal failed: " << removedTask->status;
    EXPECT_TRUE(installedId("sl").empty()) << "the package system still holds the removed package";
}

// The real Flathub, where the machine's network reaches it: the preconfigured
// remote answers, a current runtime installs system-wide through the store's
// own path, libflatpak itself holds the deployed ref with its origin and
// commit, the user installation does not, and the removal takes it away.
// A runtime is the smallest thing Flathub carries that exercises every step
// of a real system-wide installation; it is verified through libflatpak's
// own runtime query, because the store's installed list shows applications,
// as an installed page should.
TEST(StoreIntegration, FlathubRuntimeInstallsAndRemoves)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    if (!flathubConfigured(*flatpak))
        GTEST_SKIP() << "Flathub is not configured on this machine";
    // A currently maintained branch of the Freedesktop runtime: the one
    // hundreds of applications still declare, not one at the end of its
    // life.
    const std::string ref = "runtime/org.freedesktop.Platform/x86_64/26.08";

    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    // A runtime left by an earlier run goes first, so the test is the same
    // every time.
    ASSERT_NO_FATAL_FAILURE(removeIfPresent(*flatpak, ref, true));

    // The installation: a real download from the real Flathub, through the
    // real system installation.
    OperationManager::Task install;
    install.kind = OperationManager::Kind::InstallFlatpak;
    install.recordId = ref;
    install.name = ref;
    install.detail = "flathub";
    install.ids = {"flathub", ref};
    install.system = true;
    const uint64_t installed = operations->enqueue(std::move(install));
    ASSERT_TRUE(ended(*operations, installed)) << "the Flatpak installation never ended";
    const OperationManager::Task* installedTask = operations->task(installed);
    ASSERT_TRUE(installedTask);
    ASSERT_EQ(installedTask->state, OperationManager::Task::State::Done)
            << "the Flatpak installation failed: " << installedTask->status;

    // libflatpak itself holds the deployed runtime: the exact ref, in the
    // system installation, from Flathub, at a real commit -- and not in
    // the user's own installation.
    const InstalledRef systemRef = installedRef(ref, true);
    ASSERT_TRUE(systemRef.present) << "Flatpak does not hold the installed runtime";
    EXPECT_EQ(systemRef.origin, "flathub") << "the runtime did not come from Flathub";
    EXPECT_FALSE(systemRef.commit.empty()) << "the runtime deployed without a commit";
    EXPECT_FALSE(installedRef(ref, false).present) << "a system installation reached the user's own";

    // The removal, and libflatpak's own answer to it.
    OperationManager::Task remove;
    remove.kind = OperationManager::Kind::RemoveFlatpak;
    remove.recordId = ref;
    remove.name = ref;
    remove.ids = {ref};
    remove.system = true;
    const uint64_t removed = operations->enqueue(std::move(remove));
    ASSERT_TRUE(ended(*operations, removed)) << "the Flatpak removal never ended";
    const OperationManager::Task* removedTask = operations->task(removed);
    ASSERT_TRUE(removedTask);
    EXPECT_EQ(removedTask->state, OperationManager::Task::State::Done)
            << "the Flatpak removal failed: " << removedTask->status;
    EXPECT_FALSE(installedRef(ref, true).present) << "Flatpak still holds the removed runtime";
}

// A real desktop application, the whole application path: the catalog
// finds it through the Flathub metadata the machine fetched, the system
// installation installs it with the runtime it needs resolved by the
// transaction itself, the installed list shows it with Flathub as its
// source, an older commit updates to the remote's latest through the
// store's own update path, the user's own installation holds its own copy,
// the application launches in a graphical session, and the removals take
// both copies away.
TEST(StoreIntegration, FlathubApplicationInstallsUpdatesAndRemoves)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());
    if (!flathubConfigured(*flatpak))
        GTEST_SKIP() << "Flathub is not configured on this machine";
    const std::string app = "org.gnome.Calculator";
    const std::string ref = "app/" + app + "/x86_64/stable";

    // The remote's own answers, from the system installation this test
    // installs into: the latest commit, and an older one from its
    // history, for the update this test performs for real. Each lookup
    // that fails says why it failed in its own words; a failed lookup is
    // not evidence the application is missing.
    const RemoteRefAnswer latestAnswer = remoteLatestCommit(ref, true);
    ASSERT_TRUE(latestAnswer.present) << "the latest-commit lookup failed: " << latestAnswer.diagnosis;
    ASSERT_FALSE(latestAnswer.commit.empty())
            << "flathub carries the application without a commit";
    const std::string latest = latestAnswer.commit;
    const CommitHistoryAnswer historyAnswer = remoteOlderCommit(ref, true);
    ASSERT_TRUE(historyAnswer.answered)
            << "the commit-history lookup failed: " << historyAnswer.diagnosis;
    const std::string older = historyAnswer.older;

    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    // Leftovers of earlier runs go first, from both installations.
    ASSERT_NO_FATAL_FAILURE(removeIfPresent(*flatpak, ref, true));
    ASSERT_NO_FATAL_FAILURE(removeIfPresent(*flatpak, ref, false));

    // The discovery: the catalog, through the AppStream metadata the
    // machine's Flathub remote fetched, knows the application and the ref
    // Flathub carries it as.
    catalog->start();
    ASSERT_TRUE(TestDriver::waitFor([&] { return catalog->state() == Catalog::State::Ready
                                                    || catalog->state() == Catalog::State::Empty; },
                                    std::chrono::milliseconds(60000)))
            << "the catalog never answered";
    ASSERT_EQ(catalog->state(), Catalog::State::Ready)
            << "the catalog is empty: " << catalog->errorText();
    const std::shared_ptr<const AppRecord> record = catalog->byId(app);
    ASSERT_TRUE(record) << "the catalog does not know " << app;
    bool carriedByFlathub = false;
    for (const AppRecord::Flatpak& entry : record->flatpaks)
        carriedByFlathub = carriedByFlathub || entry.ref == ref;
    EXPECT_TRUE(carriedByFlathub) << "the catalog does not carry the Flathub ref";

    // The setup for a real update: the application at an older commit.
    // install itself pins no commit -- the option is update's, the
    // established tooling's way to deploy a specific revision -- so the
    // application installs at the remote's latest and an update deploys
    // the older one over it. The store's own paths take it from there.
    if (!older.empty()) {
        ASSERT_EQ(system(("flatpak install --system --noninteractive flathub " + ref
                          + " >/dev/null 2>&1")
                                 .c_str()),
                  0)
                << "could not install the application for the update setup";
        ASSERT_EQ(system(("flatpak --system update --noninteractive --commit=" + older
                          + " " + ref + " >/dev/null 2>&1")
                                 .c_str()),
                  0)
                << "could not deploy the older commit for the update";
        EXPECT_EQ(installedRef(ref, true).commit, older);
    }

    // The update, through the store's own path: the remote's latest, a
    // real version change when the history had one.
    if (!older.empty()) {
        OperationManager::Task update;
        update.kind = OperationManager::Kind::UpdateFlatpak;
        update.recordId = ref;
        update.name = record->name;
        update.ids = {ref};
        update.system = true;
        const uint64_t updated = operations->enqueue(std::move(update));
        ASSERT_TRUE(ended(*operations, updated)) << "the Flatpak update never ended";
        const OperationManager::Task* updateTask = operations->task(updated);
        ASSERT_TRUE(updateTask);
        ASSERT_EQ(updateTask->state, OperationManager::Task::State::Done)
                << "the Flatpak update failed: " << updateTask->status;
        EXPECT_EQ(installedRef(ref, true).commit, latest) << "the update did not reach the latest commit";
    }

    // Otherwise, with only one commit in the history, the application is
    // installed by the store itself, at the latest.
    if (older.empty()) {
        OperationManager::Task install;
        install.kind = OperationManager::Kind::InstallFlatpak;
        install.recordId = ref;
        install.name = record->name;
        install.detail = "flathub";
        install.ids = {"flathub", ref};
        install.system = true;
        const uint64_t installed = operations->enqueue(std::move(install));
        ASSERT_TRUE(ended(*operations, installed)) << "the Flatpak installation never ended";
        const OperationManager::Task* installedTask = operations->task(installed);
        ASSERT_TRUE(installedTask);
        ASSERT_EQ(installedTask->state, OperationManager::Task::State::Done)
                << "the Flatpak installation failed: " << installedTask->status;
        EXPECT_EQ(installedRef(ref, true).commit, latest);
    }

    // The installed state, from libflatpak itself: the ref in the system
    // installation, from Flathub, and the runtime it needs -- resolved by
    // the transaction, not by this test.
    const InstalledRef systemRef = installedRef(ref, true);
    ASSERT_TRUE(systemRef.present) << "Flatpak does not hold the installed application";
    EXPECT_EQ(systemRef.origin, "flathub") << "the application did not come from Flathub";
    const std::string runtime = installedRuntime(ref, true);
    ASSERT_FALSE(runtime.empty()) << "the installed application declares no runtime";
    const std::string runtimeRef = "runtime/" + runtime;
    EXPECT_TRUE(installedRef(runtimeRef, true).present)
            << "the installation left the application's runtime " << runtime << " unresolved";

    // The store's own installed list shows the application.
    bool listed = false;
    for (const FlatpakRefData& data : installedList(*flatpak))
        listed = listed || data.ref == ref;
    EXPECT_TRUE(listed) << "the store's installed list does not show the application";

    // The update check, against the real remote: at the latest commit, the
    // application is not an update candidate.
    {
        std::atomic<bool> answered{false};
        std::string error;
        std::vector<FlatpakRefData> updates;
        flatpak->listUpdates([&](const std::vector<FlatpakRefData>& found, const std::string& failure) {
            updates = found;
            error = failure;
            answered = true;
        });
        ASSERT_TRUE(TestDriver::waitFor([&] { return answered.load(); },
                                        std::chrono::milliseconds(120000)))
                << "the update check never answered";
        ASSERT_TRUE(error.empty()) << "the update check failed: " << error;
        for (const FlatpakRefData& data : updates)
            EXPECT_NE(data.ref, ref) << "the latest commit is still listed as an update";
    }

    // The application launches: a graphical session of the disposable
    // system (the integration environment's own display server, not the
    // native compositor -- that verification is the QEMU pass), the
    // application still running when the bounded launch window ends.
    // Before the user installation, and named for the system one: what
    // launches is the copy this test's system-scoped paths installed and
    // updated, not whichever one an unscoped run would find -- a later
    // user installation would shadow it, and the launch check would
    // verify a deployment this test never made.
    {
        const int launched = system(("dbus-run-session -- xvfb-run -a timeout 10 flatpak"
                                     " --system run " + app + " >/dev/null 2>&1")
                                            .c_str());
        system(("flatpak kill " + app + " >/dev/null 2>&1").c_str());
        EXPECT_TRUE(WIFEXITED(launched) && WEXITSTATUS(launched) == 124)
                << "the application did not stay running in its graphical session (status "
                << launched << ")";
    }

    // The user's own installation: the same application, installed there
    // by the store's own path, held by libflatpak separately.
    OperationManager::Task userInstall;
    userInstall.kind = OperationManager::Kind::InstallFlatpak;
    userInstall.recordId = ref;
    userInstall.name = record->name;
    userInstall.detail = "flathub";
    userInstall.ids = {"flathub", ref};
    userInstall.system = false;
    const uint64_t userInstalled = operations->enqueue(std::move(userInstall));
    ASSERT_TRUE(ended(*operations, userInstalled)) << "the user installation never ended";
    const OperationManager::Task* userTask = operations->task(userInstalled);
    ASSERT_TRUE(userTask);
    ASSERT_EQ(userTask->state, OperationManager::Task::State::Done)
            << "the user installation failed: " << userTask->status;
    const InstalledRef userRef = installedRef(ref, false);
    ASSERT_TRUE(userRef.present) << "the user's own installation does not hold the application";
    EXPECT_EQ(userRef.origin, "flathub");

    // The removals, and libflatpak's own answers to them.
    OperationManager::Task userRemove;
    userRemove.kind = OperationManager::Kind::RemoveFlatpak;
    userRemove.recordId = ref;
    userRemove.name = record->name;
    userRemove.ids = {ref};
    userRemove.system = false;
    const uint64_t userRemoved = operations->enqueue(std::move(userRemove));
    ASSERT_TRUE(ended(*operations, userRemoved)) << "the user removal never ended";
    ASSERT_EQ(operations->task(userRemoved)->state, OperationManager::Task::State::Done)
            << "the user removal failed: " << operations->task(userRemoved)->status;
    EXPECT_FALSE(installedRef(ref, false).present) << "the user installation still holds the application";

    OperationManager::Task remove;
    remove.kind = OperationManager::Kind::RemoveFlatpak;
    remove.recordId = ref;
    remove.name = record->name;
    remove.ids = {ref};
    remove.system = true;
    const uint64_t removed = operations->enqueue(std::move(remove));
    ASSERT_TRUE(ended(*operations, removed)) << "the system removal never ended";
    ASSERT_EQ(operations->task(removed)->state, OperationManager::Task::State::Done)
            << "the system removal failed: " << operations->task(removed)->status;
    EXPECT_FALSE(installedRef(ref, true).present) << "the system installation still holds the application";
}
