// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include <gtest/gtest.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
#include <utility>
#include <vector>

#include "base/EventLoop.h"
#include "base/File.h"
#include "tilanux/packagekit/Catalog.h"
#include "tilanux/packagekit/Installer.h"
#include "tilanux/packagekit/Operation.h"
#include "tilanux/packagekit/Updates.h"

using namespace tilanux;
using namespace tilanux::base;
using namespace tilanux::base::dbus;
using namespace tilanux::packagekit;
using namespace std::chrono_literals;

namespace {

constexpr const char* kService = "org.freedesktop.PackageKit";
constexpr const char* kPath = "/org/freedesktop/PackageKit";
constexpr const char* kTransactionInterface = "org.freedesktop.PackageKit.Transaction";

// PK_STATUS_ENUM_RUNNING, PK_STATUS_ENUM_DOWNLOAD, PK_STATUS_ENUM_INSTALL and
// PK_STATUS_ENUM_WAITING_FOR_AUTH -- the last as packagekit 1.3.1's pk-enum.h
// numbers it (31), the same value the code under test guards on.
constexpr uint32_t kStatusRunning = 3;
constexpr uint32_t kStatusDownload = 8;
constexpr uint32_t kStatusInstall = 9;
constexpr uint32_t kStatusWaitingForAuth = 31;

// The PK_TRANSACTION_FLAG_ENUM wire bits, as packagekit 1.3.1's
// pk-bitfield.h builds them: pk_bitfield_value(enum) is 1 << enum, the
// enum's own members are not the wire bits. ONLY_TRUSTED is enum 1, so its
// bit is 1 << 1; SIMULATE is enum 2, so its bit is 1 << 2.
constexpr uint64_t kWireFlagOnlyTrusted = uint64_t(1) << 1;
constexpr uint64_t kWireFlagSimulate = uint64_t(1) << 2;

// PackageKit 1.3's Packages entries: info, severity, id, summary.
using PackageEntry = std::tuple<uint32_t, uint32_t, std::string, std::string>;

// PackageKit on a connection of its own on the test's loop, so every call
// crosses the bus: the daemon and the transactions it creates.
class FakePackageKit
{
public:
    explicit FakePackageKit(EventLoop& loop)
        : m_loop(loop)
        , m_bus(Connection::open(Connection::Bus::Session, &loop))
    {
        m_daemon = std::make_unique<Object>(m_bus.get(), kPath, kService);
        m_daemon->addMethod("CreateTransaction", [this] { return createTransaction(0); });
        m_daemon->addMethod("GetTransactionList", [this] {
            std::vector<ObjectPath> paths;
            for (const auto& [path, transaction] : m_transactions) {
                if (!transaction.finished)
                    paths.push_back({path});
            }
            return paths;
        });
        EXPECT_TRUE(m_daemon->publish());
    }

    bool registerService() { return m_bus->requestName(kService); }
    void unregisterService() { m_bus->releaseName(kService); }

    // An update another process started, already downloading.
    std::string startForeignUpdate()
    {
        const std::string path = createTransaction(22).path;
        m_held = path;
        set(path, kStatusDownload, 10, true);
        return path;
    }

    // An update that ends, its object gone, right after its first look.
    void startVanishingUpdate()
    {
        const std::string path = createTransaction(22).path;
        m_transactions[path].vanishes = true;
        set(path, kStatusDownload, 10, true);
    }

    // The update held by holdUpdate, or started by startForeignUpdate.
    void progress(uint32_t status, uint32_t percentage, bool allowCancel)
    {
        set(m_held, status, percentage, allowCancel);
    }
    void finishUpdate()
    {
        finish(m_held, 1);
        m_held.clear();
    }

    std::vector<PackageEntry> updates;
    // What Resolve knows; `afterRefresh` joins it once the lists are fetched.
    std::vector<PackageEntry> known;
    std::vector<PackageEntry> afterRefresh;
    // ErrorCode's details for a refresh that fails.
    std::optional<std::string> refreshError;
    // Turns the update down as polkit does when the prompt is dismissed.
    bool refuseAuthorization = false;
    // Leaves an update running until finishUpdate() or Cancel.
    bool holdUpdate = false;
    // Leaves an installation waiting for the password, as polkit does.
    bool holdAuthorization = false;
    // Fails the update with this ErrorCode, as the daemon does when the
    // transaction cannot be committed.
    std::optional<std::pair<uint32_t, std::string>> updateError;

    // Every transaction method called, with its arguments.
    std::vector<std::string> calls;
    std::vector<std::vector<std::string>> hints;
    // The requests the daemon answered with a plan only: first the
    // transaction's path, then what the plan was asked about. Anything a
    // simulation touched that also reached the committed lists below would
    // be a transaction-safety defect.
    std::vector<std::pair<std::string, std::vector<std::string>>> simulated;
    // What the fake system actually changed.
    std::vector<std::vector<std::string>> committedFiles;
    std::vector<std::vector<std::string>> committedRemovals;

private:
    struct Fake
    {
        std::unique_ptr<Object> object;
        uint32_t role = 0;
        uint32_t status = 0;
        uint32_t percentage = 101;
        bool allowCancel = true;
        bool finished = false;
        bool vanishes = false;
    };

    ObjectPath createTransaction(uint32_t role)
    {
        const std::string path = "/" + std::to_string(++m_count) + "_test";
        Fake& fake = m_transactions[path];
        fake.role = role;
        fake.object = std::make_unique<Object>(m_bus.get(), path, kTransactionInterface);
        Object* object = fake.object.get();
        object->addProperty("Role", [this, path] {
            Fake& fake = m_transactions[path];
            if (fake.vanishes) {
                m_loop.startTimer(0ms, false, [this, path] {
                    Fake& gone = m_transactions[path];
                    gone.finished = true;
                    gone.object.reset();
                });
            }
            return fake.role;
        });
        object->addProperty("Status", [this, path] { return m_transactions[path].status; });
        object->addProperty("Percentage", [this, path] { return m_transactions[path].percentage; });
        object->addProperty("AllowCancel", [this, path] { return m_transactions[path].allowCancel; });
        object->addProperty("TransactionFlags", [] { return uint64_t(1) << 1; });
        object->addSignal("Packages", "a(uuss)");
        object->addSignal("Details", "a{sv}");
        object->addSignal("ErrorCode", "us");
        object->addSignal("Finished", "uu");
        object->addMethod("SetHints", [this](const std::vector<std::string>& list) { hints.push_back(list); });
        object->addMethod("Cancel", [this, path] {
            calls.push_back("Cancel");
            if (path != m_held)
                return;
            m_held.clear();
            finish(path, 3);
        });
        object->addMethod("RefreshCache", [this, path, object](bool force) {
            calls.push_back(std::string("RefreshCache ") + (force ? "true" : "false"));
            if (refreshError)
                object->emitSignal("ErrorCode", uint32_t(2), *refreshError);
            else
                known.insert(known.end(), afterRefresh.begin(), afterRefresh.end());
            finish(path, refreshError ? 2 : 1);
        });
        object->addMethod("Resolve", [this, path, object](uint64_t filter, const std::vector<std::string>& names) {
            calls.push_back("Resolve " + std::to_string(filter) + " " + names.front());
            std::vector<PackageEntry> found;
            for (const PackageEntry& entry : known) {
                if (std::get<2>(entry).rfind(names.front() + ";", 0) == 0)
                    found.push_back(entry);
            }
            object->emitSignal("Packages", found);
            finish(path, 1);
        });
        object->addMethod("InstallPackages", [this, path, object](uint64_t flags, const std::vector<std::string>& ids) {
            calls.push_back("InstallPackages " + std::to_string(flags) + " " + ids.front());
            if (refuseAuthorization) {
                object->emitSignal("ErrorCode", uint32_t(48), std::string("Failed to obtain authentication."));
                finish(path, 2);
                return;
            }
            m_held = path;
            if (holdAuthorization) {
                set(path, kStatusWaitingForAuth, 101, true);
                return;
            }
            set(path, kStatusDownload, 0, true);
            if (!holdUpdate) {
                set(path, kStatusInstall, 50, false);
                finishUpdate();
            }
        });
        object->addMethod("GetUpdates", [this, path, object](uint64_t filter) {
            calls.push_back("GetUpdates " + std::to_string(filter));
            object->emitSignal("Packages", updates);
            finish(path, 1);
        });
        // The local-file protocol, exactly as the daemon's own interface
        // definition takes it: InstallFiles carries the flags and the
        // files' paths ("tas"), GetDetailsLocal the paths alone ("as") --
        // the typed handlers refuse a call of any other shape. A simulated
        // call answers the plan and changes nothing; a committed one is
        // what changes the system.
        object->addMethod("InstallFiles",
                          [this, path, object](uint64_t flags, const std::vector<std::string>& files) {
                              std::string entry = "InstallFiles " + std::to_string(flags);
                              for (const std::string& file : files)
                                  entry += " " + file;
                              calls.push_back(entry);
                              if (flags & kWireFlagSimulate) {
                                  simulated.push_back(std::make_pair(path, files));
                                  std::vector<PackageEntry> plan;
                                  for (const std::string& file : files)
                                      plan.push_back({12, 0, "sl;6.0-1;amd64;local", "displays animations"});
                                  object->emitSignal("Packages", plan);
                                  finish(path, 1);
                                  return;
                              }
                              if (refuseAuthorization) {
                                  object->emitSignal("ErrorCode", uint32_t(48),
                                                     std::string("Failed to obtain authentication."));
                                  finish(path, 2);
                                  return;
                              }
                              committedFiles.push_back(files);
                              set(path, kStatusInstall, 50, false);
                              finish(path, 1);
                          });
        object->addMethod("GetDetailsLocal", [this, path, object](const std::vector<std::string>& files) {
            std::string entry = "GetDetailsLocal";
            for (const std::string& file : files)
                entry += " " + file;
            calls.push_back(entry);
            object->emitSignal("Details", std::map<std::string, Variant>{
                    {"package-id", Variant(std::string("sl;6.0-1;amd64;"))},
                    {"summary", Variant(std::string("displays animations"))},
            });
            finish(path, 1);
        });
        object->addMethod("RemovePackages",
                          [this, path, object](uint64_t flags, const std::vector<std::string>& ids, bool allowDeps,
                                               bool autoremove) {
                              std::string entry = "RemovePackages " + std::to_string(flags);
                              for (const std::string& id : ids)
                                  entry += " " + id;
                              entry += allowDeps ? " true" : " false";
                              entry += autoremove ? " true" : " false";
                              calls.push_back(entry);
                              if (flags & kWireFlagSimulate) {
                                  simulated.push_back(std::make_pair(path, ids));
                                  std::vector<PackageEntry> plan;
                                  for (const std::string& id : ids)
                                      plan.push_back({13, 0, id, "would be taken"});
                                  object->emitSignal("Packages", plan);
                                  finish(path, 1);
                                  return;
                              }
                              committedRemovals.push_back(ids);
                              finish(path, 1);
                          });
        object->addMethod("UpdatePackages", [this, path, object](uint64_t flags, const std::vector<std::string>& ids) {
            std::string entry = "UpdatePackages " + std::to_string(flags);
            for (const std::string& id : ids)
                entry += " " + id;
            calls.push_back(entry);
            m_transactions[path].role = 22;
            if (refuseAuthorization) {
                object->emitSignal("ErrorCode", uint32_t(48), std::string("Failed to obtain authentication."));
                finish(path, 2);
                return;
            }
            if (updateError) {
                object->emitSignal("ErrorCode", updateError->first, updateError->second);
                finish(path, 2);
                return;
            }
            m_held = path;
            set(path, kStatusDownload, 0, true);
            if (!holdUpdate) {
                set(path, kStatusInstall, 50, false);
                finishUpdate();
            }
        });
        EXPECT_TRUE(object->publish());
        return {path};
    }

    void set(const std::string& path, uint32_t status, uint32_t percentage, bool allowCancel)
    {
        Fake& fake = m_transactions[path];
        fake.status = status;
        fake.percentage = percentage;
        std::vector<std::string> changed {"Status", "Percentage"};
        if (std::exchange(fake.allowCancel, allowCancel) != allowCancel)
            changed.push_back("AllowCancel");
        fake.object->emitPropertiesChanged(changed);
    }

    void finish(const std::string& path, uint32_t exit)
    {
        Fake& fake = m_transactions[path];
        fake.finished = true;
        fake.object->emitSignal("Finished", exit, uint32_t(10));
    }

    EventLoop& m_loop;
    std::unique_ptr<Connection> m_bus;
    std::unique_ptr<Object> m_daemon;
    std::map<std::string, Fake> m_transactions;
    int m_count = 0;
    std::string m_held;
};

class UpdatesTest : public testing::Test
{
protected:
    void SetUp() override
    {
        if (!Connection::session(&m_loop))
            GTEST_SKIP() << "No session bus; run the tests in dbus-run-session";
        m_fake = std::make_unique<FakePackageKit>(m_loop);
        ASSERT_TRUE(m_fake->registerService());
        m_fake->updates = {
            {5, 0, "tzdata;2026f-0+deb13u1;all;debian-stable-updates", "time zone and daylight-saving time data"},
            {9, 0, "linux-image-amd64;6.12.99-1;amd64;debian-stable", "Linux for 64-bit PCs"},
            {8, 6, "openssl;3.5.4-1~deb13u2;amd64;debian-security", "Secure Sockets Layer toolkit"},
        };
    }

    bool waitFor(const std::function<bool()>& condition)
    {
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline)
                return false;
            runFor(5ms);
        }
        return true;
    }

    void runFor(std::chrono::milliseconds time)
    {
        const int timer = m_loop.startTimer(time, false, [this] { m_loop.quit(); });
        m_loop.run();
        m_loop.stopTimer(timer);
    }

    bool settlesIn(Updates& updates, Updates::State state)
    {
        return waitFor([&] { return updates.state() == state; });
    }

    Connection* bus() { return Connection::session(&m_loop); }

    EventLoop m_loop;
    std::unique_ptr<FakePackageKit> m_fake;
};

} // namespace

TEST_F(UpdatesTest, LoadsWithoutFetchingTheLists)
{
    Updates updates(bus());
    EXPECT_EQ(updates.state(), Updates::State::Unknown);
    updates.load();
    EXPECT_EQ(updates.state(), Updates::State::Checking);
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"GetUpdates 2"}));

    // Held-back packages are left out, the rest sorted by name.
    ASSERT_EQ(updates.packages().size(), 2u);
    EXPECT_EQ(updates.packages()[0].name(), "openssl");
    EXPECT_EQ(updates.packages()[0].version(), "3.5.4-1~deb13u2");
    EXPECT_EQ(updates.packages()[0].summary, "Secure Sockets Layer toolkit");
    EXPECT_EQ(updates.packages()[1].name(), "tzdata");
    EXPECT_EQ(updates.packages()[1].version(), "2026f-0+deb13u1");
}

TEST_F(UpdatesTest, ChecksAfterFetchingTheLists)
{
    Updates updates(bus());
    updates.check(false);
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"RefreshCache false", "GetUpdates 2"}));
    ASSERT_EQ(m_fake->hints.size(), 2u);
    EXPECT_EQ(m_fake->hints[0], (std::vector<std::string>{"interactive=false", "background=true"}));

    m_fake->calls.clear();
    m_fake->hints.clear();
    m_fake->updates.clear();
    updates.check(true);
    ASSERT_TRUE(settlesIn(updates, Updates::State::UpToDate));
    EXPECT_TRUE(updates.packages().empty());
    ASSERT_EQ(m_fake->hints.size(), 2u);
    EXPECT_EQ(m_fake->hints[0], (std::vector<std::string>{"interactive=true"}));
}

TEST_F(UpdatesTest, AFailedRefreshIsAnError)
{
    m_fake->refreshError = "Cannot download the package lists";
    Updates updates(bus());
    updates.check(true);
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), "Cannot download the package lists");
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"RefreshCache false"}));

    // A later check starts over.
    m_fake->refreshError.reset();
    updates.check(true);
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    EXPECT_EQ(updates.error(), "");
}

TEST_F(UpdatesTest, InstallsDownloadingThenInstalling)
{
    m_fake->holdUpdate = true;
    Updates updates(bus());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    int installed = 0;
    Subscription subscription = updates.installed.connect([&] { ++installed; });

    updates.update(true);
    EXPECT_EQ(updates.state(), Updates::State::Updating);
    EXPECT_EQ(updates.phase(), Updates::Phase::Downloading);
    ASSERT_TRUE(waitFor([&] { return m_fake->calls.size() == 2; }));
    // Only trusted packages, installed now.
    EXPECT_EQ(m_fake->calls[1], "UpdatePackages 2 openssl;3.5.4-1~deb13u2;amd64;debian-security "
                                "tzdata;2026f-0+deb13u1;all;debian-stable-updates");
    ASSERT_TRUE(waitFor([&] { return updates.canCancel(); }));

    m_fake->progress(kStatusDownload, 42, true);
    ASSERT_TRUE(waitFor([&] { return updates.progress() == 42; }));
    EXPECT_EQ(updates.phase(), Updates::Phase::Downloading);
    EXPECT_TRUE(updates.canCancel());

    // Once it installs, it can no longer be stopped.
    m_fake->progress(kStatusInstall, 80, false);
    ASSERT_TRUE(waitFor([&] { return updates.progress() == 80; }));
    EXPECT_EQ(updates.phase(), Updates::Phase::Installing);
    EXPECT_FALSE(updates.canCancel());
    EXPECT_EQ(installed, 0);

    m_fake->updates.clear();
    m_fake->finishUpdate();
    ASSERT_TRUE(settlesIn(updates, Updates::State::UpToDate));
    EXPECT_EQ(installed, 1);
    EXPECT_EQ(m_fake->calls.back(), "GetUpdates 2");
}

TEST_F(UpdatesTest, ADismissedPasswordPromptLeavesTheUpdatesAvailable)
{
    m_fake->refuseAuthorization = true;
    Updates updates(bus());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    std::vector<Updates::State> states;
    Subscription subscription = updates.changed.connect([&] { states.push_back(updates.state()); });
    updates.update(true);
    ASSERT_TRUE(waitFor([&] { return states.size() >= 2; }));
    EXPECT_EQ(states.back(), Updates::State::Available);
    EXPECT_EQ(updates.error(), "");
    EXPECT_EQ(updates.packages().size(), 2u);
}

namespace {

// The reason recovery protection's hook recorded when it stopped the update,
// written as tilanux-recovery writes the status file.
class RecoveryRecord
{
public:
    RecoveryRecord() { EXPECT_TRUE(m_directory.isValid()); }

    RecoveryStatusFile file() const { return {path(), ::geteuid()}; }

    void write(const std::string& decision, std::chrono::system_clock::time_point time)
    {
        const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
        std::tm utc{};
        ASSERT_NE(::gmtime_r(&seconds, &utc), nullptr);
        char timestamp[32];
        ASSERT_GT(std::strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", &utc), 0u);
        {
            std::ofstream out(path(), std::ios::binary | std::ios::trunc);
            out << R"({"state":"enabled","decision":")" << decision << R"(","reason":")" << kRecoveryReason
                << R"(","timestamp":")" << timestamp << "\"}\n";
        }
        ASSERT_EQ(::chmod(path().c_str(), 0644), 0);
    }

    static constexpr const char* kRecoveryReason =
        "Recovery protection stopped this package change before any package changed. The root file system has "
        "1.0 GiB (1073741824 bytes) free, less than the 4.0 GiB (4294967296 bytes) recovery protection keeps free "
        "for a snapshot.";

private:
    std::string path() const { return m_directory.path() + "/status.json"; }

    tilanux::base::file::TemporaryDirectory m_directory{"/tmp", "tilanux-updates-recovery-test"};
};

// PackageKit's APT backend, when the Pre-Install-Pkgs hook stopped APT.
constexpr const char* kHookFailure =
    "Error while running the transaction: \nE: Sub-process /usr/bin/tilanux-recovery snapshot || [ ! -e "
    "/usr/bin/tilanux-recovery ] returned an error code (1)\nE: Failure running script /usr/bin/tilanux-recovery "
    "snapshot || [ ! -e /usr/bin/tilanux-recovery ]";

} // namespace

TEST_F(UpdatesTest, AnUpdateRecoveryProtectionStoppedShowsItsReason)
{
    RecoveryRecord record;
    m_fake->updateError = std::make_pair(kErrorTransactionError, std::string(kHookFailure));
    Updates updates(bus(), record.file());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));

    updates.update(true);
    // The hook runs, and records its refusal, while the update runs.
    record.write("refused", std::chrono::system_clock::now());
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), RecoveryRecord::kRecoveryReason);
}

TEST_F(UpdatesTest, OnlyARefusalOfThisUpdateReplacesPackageKitsError)
{
    RecoveryRecord record;
    Updates updates(bus(), record.file());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));

    // A refusal recorded before the update started was another transaction's.
    m_fake->updateError = std::make_pair(kErrorTransactionError, std::string(kHookFailure));
    record.write("refused", std::chrono::system_clock::now() - std::chrono::hours(1));
    updates.update(true);
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), kHookFailure);

    // A failure that is not the hook's keeps PackageKit's text, whatever
    // the record says.
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    m_fake->updateError = std::make_pair(uint32_t(10), std::string("Failed to download packages"));
    updates.update(true);
    record.write("refused", std::chrono::system_clock::now());
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), "Failed to download packages");

    // So does a hook that recorded something other than a refusal.
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    m_fake->updateError = std::make_pair(kErrorTransactionError, std::string(kHookFailure));
    updates.update(true);
    record.write("snapshot", std::chrono::system_clock::now());
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), kHookFailure);
}

TEST_F(UpdatesTest, AStoppedUpdateIsAvailableAgain)
{
    m_fake->holdUpdate = true;
    Updates updates(bus());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    updates.update(true);
    ASSERT_TRUE(waitFor([&] { return m_fake->calls.size() == 2; }));
    EXPECT_TRUE(updates.canCancel());

    std::vector<Updates::State> states;
    Subscription changed = updates.changed.connect([&] { states.push_back(updates.state()); });
    updates.cancel();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    EXPECT_EQ(m_fake->calls.back(), "Cancel");
    EXPECT_EQ(states, std::vector<Updates::State>{Updates::State::Available});
    EXPECT_EQ(updates.error(), "");
    EXPECT_EQ(updates.packages().size(), 2u);

    // Stopped before PackageKit had it, nothing runs.
    m_fake->calls.clear();
    updates.update(true);
    updates.cancel();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    runFor(50ms);
    EXPECT_TRUE(m_fake->calls.empty());
}

TEST_F(UpdatesTest, FollowsAnUpdateAlreadyRunning)
{
    m_fake->startForeignUpdate();
    Updates updates(bus());
    int installed = 0;
    Subscription subscription = updates.installed.connect([&] { ++installed; });
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Updating));
    ASSERT_TRUE(waitFor([&] { return updates.progress() == 10; }));
    EXPECT_TRUE(updates.canCancel());
    EXPECT_TRUE(std::find(m_fake->calls.begin(), m_fake->calls.end(), "GetUpdates 2") == m_fake->calls.end());

    m_fake->progress(kStatusInstall, 70, false);
    ASSERT_TRUE(waitFor([&] { return updates.phase() == Updates::Phase::Installing; }));
    m_fake->updates.clear();
    m_fake->finishUpdate();
    ASSERT_TRUE(settlesIn(updates, Updates::State::UpToDate));
    EXPECT_EQ(installed, 1);
}

TEST_F(UpdatesTest, AnUpdateGoneBeforeItIsFollowedIsNoInstall)
{
    m_fake->startVanishingUpdate();
    Updates updates(bus());
    int installed = 0;
    std::vector<Updates::State> states;
    Subscription installs = updates.installed.connect([&] { ++installed; });
    Subscription changed = updates.changed.connect([&] { states.push_back(updates.state()); });
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    EXPECT_TRUE(std::find(states.begin(), states.end(), Updates::State::Updating) != states.end());
    EXPECT_EQ(installed, 0);
    EXPECT_EQ(updates.error(), "");
    EXPECT_EQ(m_fake->calls.back(), "GetUpdates 2");
}

TEST_F(UpdatesTest, AFailedBackgroundCheckChangesNothing)
{
    Updates updates(bus());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    const std::vector<Package> listed = updates.packages();

    std::vector<bool> finished;
    std::vector<Updates::State> states;
    Subscription checked = updates.checkFinished.connect([&](bool success) { finished.push_back(success); });
    Subscription changed = updates.changed.connect([&] { states.push_back(updates.state()); });
    m_fake->refreshError = "Cannot download the package lists";
    m_fake->hints.clear();
    updates.checkInBackground();
    EXPECT_TRUE(updates.isCheckingInBackground());
    EXPECT_EQ(updates.state(), Updates::State::Available);
    ASSERT_TRUE(waitFor([&] { return !finished.empty(); }));
    EXPECT_EQ(finished, std::vector<bool>{false});
    EXPECT_FALSE(updates.isCheckingInBackground());
    EXPECT_TRUE(states.empty());
    EXPECT_EQ(updates.state(), Updates::State::Available);
    EXPECT_EQ(updates.error(), "");
    ASSERT_EQ(updates.packages().size(), listed.size());
    EXPECT_EQ(updates.packages()[0].id, listed[0].id);
    EXPECT_EQ(m_fake->hints[0], (std::vector<std::string>{"interactive=false", "background=true"}));

    // One that goes through shows its result without passing through Checking.
    m_fake->refreshError.reset();
    m_fake->updates.push_back({5, 0, "zstd;1.5.7+dfsg-1;amd64;debian-stable", "fast lossless compression"});
    updates.checkInBackground();
    ASSERT_TRUE(waitFor([&] { return finished.size() == 2; }));
    EXPECT_TRUE(finished[1]);
    EXPECT_EQ(states, std::vector<Updates::State>{Updates::State::Available});
    EXPECT_EQ(updates.packages().size(), 3u);
}

TEST_F(UpdatesTest, ACheckTakesOverFromABackgroundOne)
{
    m_fake->refreshError = "Cannot download the package lists";
    Updates updates(bus());
    updates.load();
    ASSERT_TRUE(settlesIn(updates, Updates::State::Available));
    updates.checkInBackground();
    updates.check(true);
    EXPECT_FALSE(updates.isCheckingInBackground());
    // A check from the user shows its failure.
    ASSERT_TRUE(settlesIn(updates, Updates::State::Error));
    EXPECT_EQ(updates.error(), "Cannot download the package lists");
}

using InstallerTest = UpdatesTest;

TEST_F(InstallerTest, InstallsAPackageTheListsKnow)
{
    m_fake->known = {{2, 0, "zsh;5.9-8;all;debian-stable-main", "shell with lots of features"}};
    m_fake->holdUpdate = true;
    Installer installer(bus());
    installer.install("zsh");
    EXPECT_EQ(installer.state(), Installer::State::Looking);
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Downloading; }));
    ASSERT_TRUE(waitFor([&] { return installer.canCancel(); }));
    // Only trusted packages, and no fetch of lists that know the name.
    EXPECT_EQ(m_fake->calls,
              (std::vector<std::string>{"Resolve 2 zsh", "InstallPackages 2 zsh;5.9-8;all;debian-stable-main"}));
    ASSERT_FALSE(m_fake->hints.empty());
    EXPECT_EQ(m_fake->hints.back(), (std::vector<std::string>{"interactive=true"}));

    // The download is the first half and the installation the second.
    m_fake->progress(kStatusDownload, 42, true);
    ASSERT_TRUE(waitFor([&] { return installer.progress() == 21; }));
    EXPECT_EQ(installer.state(), Installer::State::Downloading);

    // A step in between reports a percentage of its own.
    m_fake->progress(kStatusRunning, 5, true);
    m_fake->progress(kStatusInstall, 20, false);
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Installing; }));
    EXPECT_EQ(installer.progress(), 60);
    EXPECT_FALSE(installer.canCancel());

    // Neither the state nor the progress goes back.
    m_fake->progress(kStatusDownload, 10, false);
    m_fake->progress(kStatusInstall, 80, false);
    ASSERT_TRUE(waitFor([&] { return installer.progress() == 90; }));
    EXPECT_EQ(installer.state(), Installer::State::Installing);

    m_fake->finishUpdate();
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Installed; }));
}

TEST_F(InstallerTest, InstallsOnlyThePackageOfThisArchitecture)
{
#if defined(__x86_64__)
    const std::string native = "amd64";
    const std::string foreign = "arm64";
#elif defined(__aarch64__)
    const std::string native = "arm64";
    const std::string foreign = "amd64";
#else
    GTEST_SKIP();
#endif
    m_fake->known = {{2, 0, "zsh;5.9-8;" + foreign + ";debian-stable-main", "shell with lots of features"},
                     {2, 0, "zsh;5.9-8;" + native + ";debian-stable-main", "shell with lots of features"}};
    m_fake->holdUpdate = true;
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Downloading; }));
    EXPECT_EQ(m_fake->calls.back(), "InstallPackages 2 zsh;5.9-8;" + native + ";debian-stable-main");
}

TEST_F(InstallerTest, AnInstalledPackageIsInstalledAtOnce)
{
    m_fake->known = {{1, 0, "zsh;5.9-8;all;installed:debian-stable-main", "shell with lots of features"}};
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Installed; }));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"Resolve 2 zsh"}));
}

TEST_F(InstallerTest, FetchesTheListsOnceForAnUnknownName)
{
    m_fake->afterRefresh = {{2, 0, "zsh;5.9-8;all;debian-stable-main", "shell with lots of features"}};
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Installed; }));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"Resolve 2 zsh", "RefreshCache false", "Resolve 2 zsh",
                                                       "InstallPackages 2 zsh;5.9-8;all;debian-stable-main"}));
}

TEST_F(InstallerTest, ANameNoSourceHasIsUnavailable)
{
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Unavailable; }));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"Resolve 2 zsh", "RefreshCache false", "Resolve 2 zsh"}));

    // A later install starts over.
    m_fake->calls.clear();
    m_fake->known = {{2, 0, "zsh;5.9-8;all;debian-stable-main", "shell with lots of features"}};
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Installed; }));
}

TEST_F(InstallerTest, AFailedFetchIsAnError)
{
    m_fake->refreshError = "Cannot download the package lists";
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Error; }));
    EXPECT_EQ(installer.error(), "Cannot download the package lists");
}

TEST_F(InstallerTest, ADismissedPasswordPromptOrAStopIsIdleAgain)
{
    m_fake->known = {{2, 0, "zsh;5.9-8;all;debian-stable-main", "shell with lots of features"}};
    m_fake->refuseAuthorization = true;
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return m_fake->calls.size() == 2; }));
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Idle; }));
    EXPECT_EQ(installer.error(), "");

    m_fake->refuseAuthorization = false;
    m_fake->holdUpdate = true;
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Downloading && installer.canCancel(); }));
    installer.cancel();
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Idle; }));
    EXPECT_EQ(m_fake->calls.back(), "Cancel");
}

TEST_F(InstallerTest, NothingStopsItWhileThePasswordIsAskedFor)
{
    m_fake->known = {{2, 0, "zsh;5.9-8;all;debian-stable-main", "shell with lots of features"}};
    m_fake->holdAuthorization = true;
    m_fake->holdUpdate = true;
    Installer installer(bus());
    installer.install("zsh");
    ASSERT_TRUE(waitFor([&] { return m_fake->calls.size() == 2; }));
    runFor(50ms);
    EXPECT_FALSE(installer.canCancel());
    installer.cancel();
    runFor(50ms);
    EXPECT_EQ(m_fake->calls.back(), "InstallPackages 2 zsh;5.9-8;all;debian-stable-main");

    m_fake->progress(kStatusDownload, 0, true);
    ASSERT_TRUE(waitFor([&] { return installer.canCancel(); }));
    installer.cancel();
    ASSERT_TRUE(waitFor([&] { return installer.state() == Installer::State::Idle; }));
    EXPECT_EQ(m_fake->calls.back(), "Cancel");
}

TEST_F(UpdatesTest, AvailabilityFollowsTheDaemon)
{
    std::optional<bool> available;
    {
        Availability check(bus(), [&](bool answer) { available = answer; });
        ASSERT_TRUE(waitFor([&] { return available.has_value(); }));
        EXPECT_TRUE(*available);
    }

    // A session bus has no PackageKit to start either.
    m_fake->unregisterService();
    available.reset();
    Availability check(bus(), [&](bool answer) { available = answer; });
    ASSERT_TRUE(waitFor([&] { return available.has_value(); }));
    EXPECT_FALSE(*available);
}

// The local-file protocol as the daemon's own interface defines it. The
// fake's handlers are typed to the daemon's signatures -- InstallFiles
// ("tas") and GetDetailsLocal ("as") -- so a call of any other shape is
// refused by the bus itself, and the flags are recorded as the plain
// numbers the daemon will read: the corrections of the simulation flag and
// the file-descriptor signatures were exactly a protocol defect, and this
// is its regression test.
TEST_F(UpdatesTest, LocalFilesUseTheDaemonsOwnProtocol)
{
    char name[] = "/tmp/tilanux-packagekit-test-XXXXXX";
    const int fd = ::mkstemp(name);
    ASSERT_GE(fd, 0) << ::strerror(errno);
    ::write(fd, "!<arch>\ndebian-binary", 20);
    ::close(fd);
    const std::string path = name;

    Catalog catalog(bus());

    // The details of a local file: the path itself crosses the bus.
    std::optional<std::vector<Details>> details;
    catalog.localDetails({path}, [&](const std::vector<Details>& found, const Transaction::Result& result) {
        if (result.success)
            details = found;
        else
            details = std::vector<Details>();
    });
    ASSERT_TRUE(waitFor([&] { return details.has_value(); }));
    EXPECT_EQ(m_fake->calls, (std::vector<std::string>{"GetDetailsLocal " + path}));
    ASSERT_EQ(details->size(), 1u);
    EXPECT_EQ(details->front().id, "sl;6.0-1;amd64;");
    EXPECT_EQ(details->front().summary, "displays animations");

    // A path that is not absolute, or cannot be read, never crosses the bus.
    m_fake->calls.clear();
    std::optional<Transaction::Result> refused;
    catalog.localDetails({"relative/package.deb"},
                         [&](const std::vector<Details>&, const Transaction::Result& result) { refused = result; });
    ASSERT_TRUE(waitFor([&] { return refused.has_value(); }));
    EXPECT_FALSE(refused->success);
    EXPECT_FALSE(refused->error.empty());
    EXPECT_TRUE(m_fake->calls.empty());
    ::unlink(name);

    // The simulations carry the SIMULATE bit the daemon defines, and only
    // it: the plan answers, and the system keeps everything it had.
    const std::string deb = "/tmp/tilanux-packagekit-test.deb";
    ASSERT_TRUE(::close(::open(deb.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600)) == 0);
    Operation installSimulation(bus());
    std::optional<Operation::Result> simulatedResult;
    std::vector<std::string> planned;
    installSimulation.onPackages = [&](const std::vector<Package>& packages) {
        for (const Package& package : packages)
            planned.push_back(package.name());
    };
    installSimulation.onFinished = [&](const Operation::Result& result) { simulatedResult = result; };
    installSimulation.simulateInstallFiles({deb});
    ASSERT_TRUE(waitFor([&] { return simulatedResult.has_value(); }));
    EXPECT_TRUE(simulatedResult->success);
    EXPECT_EQ(m_fake->calls.back(), "InstallFiles 4 " + deb);
    EXPECT_EQ(planned, (std::vector<std::string>{"sl"}));

    Operation removalSimulation(bus());
    simulatedResult.reset();
    removalSimulation.onFinished = [&](const Operation::Result& result) { simulatedResult = result; };
    removalSimulation.simulateRemoval({"sl;6.0-1;amd64;local"}, true);
    ASSERT_TRUE(waitFor([&] { return simulatedResult.has_value(); }));
    EXPECT_TRUE(simulatedResult->success);
    EXPECT_EQ(m_fake->calls.back(), "RemovePackages 4 sl;6.0-1;amd64;local true false");

    // Nothing the simulations asked about reached the committed changes.
    EXPECT_EQ(m_fake->committedFiles.size(), 0u);
    EXPECT_EQ(m_fake->committedRemovals.size(), 0u);
    EXPECT_EQ(m_fake->simulated.size(), 2u);
    ::unlink(deb.c_str());
}

// A real installation of local files carries ONLY_TRUSTED when the caller
// asks for trusted packages only, and nothing when it does not -- the one
// untrusted path the store offers, the daemon's own authorization standing
// over it. And a committed install is the one that changes the system.
TEST_F(UpdatesTest, LocalFileInstallsCarryTheTrustTheyWereGiven)
{
    const std::string deb = "/tmp/tilanux-packagekit-test.deb";
    ASSERT_TRUE(::close(::open(deb.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600)) == 0);

    Operation trusted(bus());
    std::optional<Operation::Result> result;
    trusted.onFinished = [&](const Operation::Result& answer) { result = answer; };
    trusted.installFiles({deb}, true);
    ASSERT_TRUE(waitFor([&] { return result.has_value(); }));
    EXPECT_TRUE(result->success);
    EXPECT_EQ(m_fake->calls.back(), "InstallFiles 2 " + deb);

    Operation untrusted(bus());
    result.reset();
    untrusted.onFinished = [&](const Operation::Result& answer) { result = answer; };
    untrusted.installFiles({deb}, false);
    ASSERT_TRUE(waitFor([&] { return result.has_value(); }));
    EXPECT_TRUE(result->success);
    EXPECT_EQ(m_fake->calls.back(), "InstallFiles 0 " + deb);

    // Both were committed: the flags differ, the system changed both times.
    EXPECT_EQ(m_fake->committedFiles.size(), 2u);
    EXPECT_EQ(m_fake->simulated.size(), 0u);
    ::unlink(deb.c_str());
}

// The filters the catalog sends are the daemon's own bits: the resolve the
// store's source choice builds -- newest and this architecture -- is the
// wire value pk_bitfield_value builds for PK_FILTER_ENUM_NEWEST and
// PK_FILTER_ENUM_ARCH, not some other pair of bits.
TEST_F(UpdatesTest, ResolvesCarryTheDaemonsOwnFilterBits)
{
    m_fake->known = {{2, 0, "zsh;5.9-8;amd64;debian-stable-main", "shell with lots of features"}};
    Catalog catalog(bus());
    std::optional<Transaction::Result> result;
    catalog.resolve({"zsh"}, filter::newest | filter::arch,
                    [&](const std::vector<Package>&, const Transaction::Result& answer) { result = answer; });
    ASSERT_TRUE(waitFor([&] { return result.has_value(); }));
    EXPECT_TRUE(result->success);
    EXPECT_EQ(m_fake->calls.back(), "Resolve " + std::to_string((uint64_t(1) << 16) | (uint64_t(1) << 18)) + " zsh");
}
