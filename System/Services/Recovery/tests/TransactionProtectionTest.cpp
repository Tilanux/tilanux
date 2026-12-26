// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The transaction hook's protection of a package change against a fake
// Timeshift that behaves as Timeshift 24.06 does, with a status file of its
// own: a snapshot that cannot be taken refuses the transaction, the
// administrator's per-invocation override lets it proceed and is logged,
// and every conclusion is recorded with its reason for every user.
#include "TransactionHook.h"

#include "RecoveryStatus.h"
#include "SnapshotPolicy.h"
#include "TemporaryTree.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace tilanux::recovery;
using namespace tilanux::recovery::testing;

namespace {

const std::string kOldDigest(64, 'a');
const std::string kCurrentDigest(64, 'b');

// A Timeshift that holds its snapshots in memory. A snapshot is automatic
// exactly when its comment carries the automatic marker, as in a real
// listing.
class FakeTimeshift
{
public:
    enum class Creation {
        Succeeds,
        Fails,             // a non-zero exit
        ExitsWithoutOne,   // exit 0 and no snapshot: no snapshot device
    };

    Creation creation = Creation::Succeeds;
    bool listingFails = false;
    // Exit 0 for a deletion that leaves the snapshot in place, as
    // AppConsole.delete_snapshot does when Snapshot.remove fails.
    bool deletionKeepsSnapshots = false;
    std::optional<bool> overrideInConfigurationFiles = false;

    std::vector<TimeshiftSnapshot> snapshots;
    std::vector<std::string> created;
    std::vector<std::string> deleted;
    int menuRegenerations = 0;
    std::vector<std::string> warnings;

    void add(const std::string& name, const std::string& description)
    {
        const std::string marked = automaticSnapshotDigest(description);
        snapshots.push_back({name, {"O"}, description,
                             marked.empty() ? SnapshotKind::Manual : SnapshotKind::Automatic, marked});
    }

    SnapshotOperations operations(const std::string& statusPath)
    {
        SnapshotOperations operations;
        operations.listSnapshots = [this]() -> Outcome<std::vector<TimeshiftSnapshot>> {
            if (listingFails)
                return Failure{"timeshift --list exited with status 2"};
            return snapshots;
        };
        operations.createSnapshot = [this](std::string_view description) -> Status {
            switch (creation) {
            case Creation::Fails:
                return Failure{"timeshift --create exited with status 1: E: Failed to create snapshot"};
            case Creation::ExitsWithoutOne:
                return Done{};
            case Creation::Succeeds:
                break;
            }
            char name[32];
            std::snprintf(name, sizeof name, "2027-01-01_00-00-%02zu", created.size());
            add(name, std::string(description));
            created.emplace_back(name);
            return Done{};
        };
        operations.deleteSnapshot = [this](std::string_view name) -> Status {
            deleted.emplace_back(name);
            if (!deletionKeepsSnapshots)
                std::erase_if(snapshots, [name](const TimeshiftSnapshot& snapshot) { return snapshot.name == name; });
            return Done{};
        };
        operations.regenerateSnapshotMenu = [this]() -> Status {
            ++menuRegenerations;
            return Done{};
        };
        // The menu grub-btrfs writes is checked by SnapshotMenuTest.
        operations.checkSnapshotMenu = [](const SystemLayout&, const std::vector<TimeshiftSnapshot>&) {
            return std::vector<std::string>{};
        };
        operations.overrideInAptConfigurationFiles = [this]() -> Outcome<bool> {
            if (!overrideInConfigurationFiles)
                return Failure{"apt-config exited with status 100"};
            return *overrideInConfigurationFiles;
        };
        operations.logWarning = [this](const std::string& message) { warnings.push_back(message); };
        operations.statusPath = statusPath;
        return operations;
    }

    bool lists(const std::string& name) const
    {
        return std::any_of(snapshots.begin(), snapshots.end(),
                           [&name](const TimeshiftSnapshot& snapshot) { return snapshot.name == name; });
    }
};

class TransactionProtection : public ::testing::Test
{
protected:
    HookResult protect(UnprotectedOverride request = UnprotectedOverride::NotRequested)
    {
        return protectTransaction(timeshift.operations(statusPath()), SystemLayout{}, kCurrentDigest, 3, request);
    }

    std::string statusPath() const { return tree.path() + "/tilanux-recovery/status.json"; }

    RecoveryStatusRecord record() const
    {
        const auto read = readRecoveryStatus(statusPath());
        EXPECT_TRUE(read.ok()) << read.error();
        if (!read.ok() || !read.value()) {
            ADD_FAILURE() << "no status was recorded";
            return {};
        }
        return *read.value();
    }

    TemporaryTree tree;
    FakeTimeshift timeshift;
};

bool contains(const std::string& text, std::string_view part)
{
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_F(TransactionProtection, ASnapshotThatCannotBeTakenAbortsTheTransaction)
{
    timeshift.creation = FakeTimeshift::Creation::Fails;
    const HookResult result = protect();
    EXPECT_EQ(result.verdict, HookVerdict::Refuse);
    EXPECT_TRUE(contains(result.message, "APT stops before dpkg changes any package")) << result.message;
    EXPECT_TRUE(contains(result.message, "apt -o Tilanux::Recovery::AllowUnprotected=true")) << result.message;
    EXPECT_TRUE(timeshift.warnings.empty());

    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.state, ProtectionState::Enabled);
    EXPECT_EQ(status.decision, kRefusedDecision);
    EXPECT_TRUE(contains(status.reason, "Timeshift did not take the snapshot")) << status.reason;
    EXPECT_TRUE(contains(status.reason, "E: Failed to create snapshot")) << status.reason;
}

TEST_F(TransactionProtection, ASuccessfulExitWithoutASnapshotAbortsTheTransaction)
{
    timeshift.creation = FakeTimeshift::Creation::ExitsWithoutOne;
    const HookResult result = protect();
    EXPECT_EQ(result.verdict, HookVerdict::Refuse);
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, kRefusedDecision);
    EXPECT_TRUE(contains(status.reason, "lists no new automatic snapshot")) << status.reason;
}

TEST_F(TransactionProtection, SnapshotsThatCannotBeListedAbortTheTransaction)
{
    timeshift.listingFails = true;
    const HookResult result = protect();
    EXPECT_EQ(result.verdict, HookVerdict::Refuse);
    EXPECT_TRUE(timeshift.created.empty());
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, kRefusedDecision);
    EXPECT_TRUE(contains(status.reason, "The snapshots cannot be listed")) << status.reason;
}

TEST_F(TransactionProtection, TheOverrideLetsTheTransactionProceedAndIsLogged)
{
    timeshift.creation = FakeTimeshift::Creation::Fails;
    const HookResult result = protect(UnprotectedOverride::Requested);
    EXPECT_EQ(result.verdict, HookVerdict::Proceed);
    EXPECT_TRUE(contains(result.message, "unprotected")) << result.message;

    // To the journal: what proceeds unprotected, and what would have
    // stopped it.
    ASSERT_EQ(timeshift.warnings.size(), 2u);
    EXPECT_TRUE(contains(timeshift.warnings[0], "Tilanux::Recovery::AllowUnprotected")) << timeshift.warnings[0];
    EXPECT_TRUE(contains(timeshift.warnings[0], "unprotected")) << timeshift.warnings[0];
    EXPECT_TRUE(contains(timeshift.warnings[1], "Timeshift did not take the snapshot")) << timeshift.warnings[1];

    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, kUnprotectedDecision);
    EXPECT_TRUE(contains(status.reason, "Tilanux::Recovery::AllowUnprotected")) << status.reason;
    EXPECT_TRUE(contains(status.reason, "Timeshift did not take the snapshot")) << status.reason;
}

TEST_F(TransactionProtection, TheOverrideIsNotHonouredFromAptConfigurationFiles)
{
    timeshift.creation = FakeTimeshift::Creation::Fails;
    timeshift.overrideInConfigurationFiles = true;
    EXPECT_EQ(protect(UnprotectedOverride::Requested).verdict, HookVerdict::Refuse);
    EXPECT_TRUE(timeshift.warnings.empty());
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, kRefusedDecision);
    EXPECT_TRUE(contains(status.reason, "is set in APT's configuration files")) << status.reason;
}

TEST_F(TransactionProtection, AnOverrideWhoseOriginCannotBeEstablishedIsNotHonoured)
{
    timeshift.creation = FakeTimeshift::Creation::Fails;
    timeshift.overrideInConfigurationFiles = std::nullopt;
    EXPECT_EQ(protect(UnprotectedOverride::Requested).verdict, HookVerdict::Refuse);
    EXPECT_TRUE(timeshift.warnings.empty());
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, kRefusedDecision);
    EXPECT_TRUE(contains(status.reason, "cannot be established")) << status.reason;
}

TEST_F(TransactionProtection, ANewPackageStateIsSnapshottedPrunedAndRecorded)
{
    timeshift.add("2026-12-20_10-00-00", automaticSnapshotDescription(kOldDigest));
    timeshift.add("2026-12-21_10-00-00", "before a kernel test");
    timeshift.add("2026-12-22_10-00-00", automaticSnapshotDescription(std::string(64, 'c')));
    timeshift.add("2026-12-23_10-00-00", automaticSnapshotDescription(kOldDigest));

    const HookResult result = protect();
    EXPECT_EQ(result.verdict, HookVerdict::Proceed);
    ASSERT_EQ(timeshift.created.size(), 1u);
    const std::string& name = timeshift.created.front();
    const std::optional<TimeshiftSnapshot> newest = newestAutomaticSnapshot(timeshift.snapshots);
    ASSERT_TRUE(newest);
    EXPECT_EQ(newest->name, name);
    EXPECT_EQ(newest->dpkgStatusDigest, kCurrentDigest);

    // Four automatic snapshots: the oldest goes, the manual one stays.
    EXPECT_EQ(timeshift.deleted, std::vector<std::string>{"2026-12-20_10-00-00"});
    EXPECT_TRUE(timeshift.lists("2026-12-21_10-00-00"));
    EXPECT_EQ(timeshift.menuRegenerations, 1);
    EXPECT_TRUE(timeshift.warnings.empty());

    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, snapshotDecisionName(SnapshotDecision::Snapshot));
    EXPECT_TRUE(contains(status.reason, "Took the automatic snapshot " + name)) << status.reason;
    EXPECT_FALSE(contains(status.reason, "Warning")) << status.reason;
    ASSERT_TRUE(status.snapshots);
    std::vector<std::string> recorded;
    for (const TimeshiftSnapshot& snapshot : *status.snapshots)
        recorded.push_back(snapshot.name);
    std::sort(recorded.begin(), recorded.end());
    EXPECT_EQ(recorded, (std::vector<std::string>{"2026-12-21_10-00-00", "2026-12-22_10-00-00",
                                                  "2026-12-23_10-00-00", name}));
}

TEST_F(TransactionProtection, AnAlreadyCapturedStateTakesNoSnapshot)
{
    timeshift.add("2026-12-20_10-00-00", automaticSnapshotDescription(kOldDigest));
    timeshift.add("2026-12-23_10-00-00", automaticSnapshotDescription(kCurrentDigest));
    // A newer manual snapshot does not count.
    timeshift.add("2026-12-24_10-00-00", "before a kernel test");

    EXPECT_EQ(protect().verdict, HookVerdict::Proceed);
    EXPECT_TRUE(timeshift.created.empty());
    EXPECT_TRUE(timeshift.deleted.empty());
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, snapshotDecisionName(SnapshotDecision::AlreadyCaptured));
    EXPECT_TRUE(contains(status.reason, "2026-12-23_10-00-00 already holds the current package state"))
        << status.reason;
}

TEST_F(TransactionProtection, AnOldSnapshotStillListedAfterItsDeletionIsReported)
{
    timeshift.deletionKeepsSnapshots = true;
    for (const char* name : {"2026-12-20_10-00-00", "2026-12-21_10-00-00", "2026-12-22_10-00-00"})
        timeshift.add(name, automaticSnapshotDescription(kOldDigest));

    // The transaction is protected by its confirmed snapshot; the failed
    // pruning is a warning with it, not a silent success.
    EXPECT_EQ(protect().verdict, HookVerdict::Proceed);
    EXPECT_EQ(timeshift.deleted, std::vector<std::string>{"2026-12-20_10-00-00"});
    const RecoveryStatusRecord status = record();
    EXPECT_EQ(status.decision, snapshotDecisionName(SnapshotDecision::Snapshot));
    EXPECT_TRUE(contains(status.reason, "Warning: Timeshift reported deleting the automatic snapshot "
                                        "2026-12-20_10-00-00, but it is still listed"))
        << status.reason;
}
