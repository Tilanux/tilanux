// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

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
// nothing here mocks a backend, so what passes, passed against the real
// one. They are labelled `integration` and skipped, not weakened, where a
// service is genuinely not there.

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
// an apt-get download of a small one, into the working directory.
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
    return found;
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

} // namespace

// The native catalog answers through the real PackageKit: a package every
// Debian system carries is found installed, with its version.
TEST(StoreIntegration, PackageKitResolvesTheSystemOwn)
{
    if (!packageKitAvailable())
        GTEST_SKIP() << "no PackageKit on this machine's system bus";

    std::atomic<bool> answered{false};
    std::atomic<bool> found{false};
    tilanux::packagekit::Catalog catalog(tilanux::base::dbus::Connection::system());
    catalog.resolve({"bash"}, tilanux::packagekit::filter::installed,
                    [&](const std::vector<tilanux::packagekit::Package>& packages,
                        const tilanux::packagekit::Transaction::Result& result) {
                        for (const tilanux::packagekit::Package& package : packages)
                            found = found || (package.name() == "bash" && !package.version().empty());
                        answered = result.success || !packages.empty();
                    });
    ASSERT_TRUE(TestDriver::waitFor([&] { return answered.load(); },
                                    std::chrono::milliseconds(30000)));
    EXPECT_TRUE(found.load());
}

// A real, signed local .deb: inspected without running anything from it,
// installed through PackageKit, verified by the package system itself, and
// removed again -- the whole local-file path against the real backend.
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

    // The inspection: the file's own details first.
    std::atomic<bool> detailsAnswered{false};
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
                                detailsAnswered = !details.empty() || result.success;
                            });
    ASSERT_TRUE(TestDriver::waitFor([&] { return detailsAnswered.load(); },
                                    std::chrono::milliseconds(60000)))
            << "the local package's details never answered";
    ASSERT_EQ(inspectedName, "sl");

    // The simulation of the installation: nothing changes, the plan
    // answers.
    auto simulation = std::make_unique<tilanux::packagekit::Operation>();
    std::atomic<bool> simulated{false};
    std::atomic<bool> wouldInstall{false};
    simulation->onPackages = [&](const std::vector<tilanux::packagekit::Package>& packages) {
        for (const tilanux::packagekit::Package& package : packages)
            wouldInstall = wouldInstall || package.name() == "sl";
    };
    simulation->onFinished = [&](const tilanux::packagekit::Operation::Result& result) {
        simulated = result.success || result.cancelled;
    };
    simulation->simulateInstallFiles({path});
    ASSERT_TRUE(TestDriver::waitFor([&] { return simulated.load(); },
                                    std::chrono::milliseconds(60000)))
            << "the installation simulation never answered";
    EXPECT_TRUE(wouldInstall.load()) << "the simulation did not plan the package";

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
// remote answers, a runtime installs system-wide, the installed state is
// real, and the removal takes it away. A runtime is the smallest thing
// Flathub carries that exercises every step of a real installation.
TEST(StoreIntegration, FlathubRuntimeInstallsAndRemoves)
{
    auto flatpak = std::make_unique<FlatpakWorker>(&tilanux::ui::Application::instance()->loop());

    // The preconfigured remote answers first.
    std::atomic<bool> remotesAnswered{false};
    std::atomic<bool> flathubConfigured{false};
    flatpak->listRemotes([&](const std::vector<SoftwareSource>& sources, const std::string&) {
        for (const SoftwareSource& source : sources)
            flathubConfigured = flathubConfigured
                    || source.detail.find("dl.flathub.org") != std::string::npos;
        remotesAnswered = true;
    });
    ASSERT_TRUE(TestDriver::waitFor([&] { return remotesAnswered.load(); },
                                    std::chrono::milliseconds(30000)));
    if (!flathubConfigured.load())
        GTEST_SKIP() << "Flathub is not configured on this machine";
    const std::string ref = "runtime/org.freedesktop.Platform/x86_64/23.08";

    auto catalog = std::make_unique<Catalog>(&tilanux::ui::Application::instance()->loop(),
                                             tilanux::base::dbus::Connection::system(), flatpak.get());
    auto operations = std::make_unique<OperationManager>(catalog.get(), flatpak.get());

    // The worker's own answer to what is installed; a runtime left by an
    // earlier run goes first, so the test is the same every time.
    const auto installedRefs = [&]() {
        std::atomic<bool> answered{false};
        std::vector<FlatpakRefData> installed;
        flatpak->listInstalled([&](const std::vector<FlatpakRefData>& refs, const std::string&) {
            installed = refs;
            answered = true;
        });
        TestDriver::waitFor([&] { return answered.load(); }, std::chrono::milliseconds(30000));
        return installed;
    };
    for (const FlatpakRefData& data : installedRefs()) {
        if (data.ref != ref)
            continue;
        std::atomic<bool> removed{false};
        flatpak->uninstall(ref, true, [&](const std::string&) { removed = true; });
        ASSERT_TRUE(TestDriver::waitFor([&] { return removed.load(); },
                                        std::chrono::milliseconds(120000)));
    }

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

    // The installed state answers from Flatpak itself.
    bool verified = false;
    for (const FlatpakRefData& data : installedRefs())
        verified = verified || data.ref == ref;
    EXPECT_TRUE(verified) << "Flatpak does not hold the installed runtime";

    // The removal.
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

    bool gone = true;
    for (const FlatpakRefData& data : installedRefs())
        gone = gone && data.ref != ref;
    EXPECT_TRUE(gone) << "Flatpak still holds the removed runtime";
}
