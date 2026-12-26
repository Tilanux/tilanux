// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// The transaction hook's pure rules on concrete cases: when to take an
// automatic snapshot, which automatic snapshots retention removes, and
// which listed snapshot a creation added.
#include "SnapshotPolicy.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace tilanux::recovery;

namespace {

const std::string kDigestA(64, 'a');
const std::string kDigestB(64, 'b');

TimeshiftSnapshot automatic(const std::string& name, const std::string& digest)
{
    return {name, {"O"}, automaticSnapshotDescription(digest), SnapshotKind::Automatic, digest};
}

TimeshiftSnapshot manual(const std::string& name)
{
    return {name, {"O"}, "before a kernel test", SnapshotKind::Manual, ""};
}

SnapshotConditions protectedChange()
{
    SnapshotConditions conditions;
    conditions.protectionEnabled = true;
    conditions.changesPackages = true;
    conditions.targetsRunningSystem = true;
    conditions.setupPending = false;
    conditions.rootIsAtSubvolume = true;
    conditions.currentDigest = kDigestA;
    conditions.newestAutomaticDigest = kDigestB;
    return conditions;
}

} // namespace

TEST(SnapshotDecision, SnapshotsAProtectedChangeOfANewState)
{
    EXPECT_EQ(decideSnapshot(protectedChange()), SnapshotDecision::Snapshot);

    SnapshotConditions first = protectedChange();
    first.newestAutomaticDigest.reset(); // no automatic snapshot yet
    EXPECT_EQ(decideSnapshot(first), SnapshotDecision::Snapshot);
}

TEST(SnapshotDecision, EachUnmetConditionDecides)
{
    SnapshotConditions conditions = protectedChange();
    conditions.protectionEnabled = false;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::ProtectionOff);

    conditions = protectedChange();
    conditions.changesPackages = false;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::NoPackageChange);

    conditions = protectedChange();
    conditions.targetsRunningSystem = false;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::OtherRoot);

    conditions = protectedChange();
    conditions.setupPending = true;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::SetupPending);

    conditions = protectedChange();
    conditions.rootIsAtSubvolume = false;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::NotAtSubvolume);

    conditions = protectedChange();
    conditions.newestAutomaticDigest = kDigestA;
    EXPECT_EQ(decideSnapshot(conditions), SnapshotDecision::AlreadyCaptured);

    // The first unmet condition decides, whatever the later ones are.
    SnapshotConditions disabledChroot = protectedChange();
    disabledChroot.protectionEnabled = false;
    disabledChroot.targetsRunningSystem = false;
    EXPECT_EQ(decideSnapshot(disabledChroot), SnapshotDecision::ProtectionOff);
}

TEST(SnapshotRetention, KeepsTheNewestAutomaticAndEveryManual)
{
    // Listed out of order; names are creation times.
    const std::vector<TimeshiftSnapshot> snapshots = {
        automatic("2026-12-24_10-00-00", kDigestA), manual("2026-01-01_08-00-00"),
        automatic("2026-12-20_10-00-00", kDigestB), automatic("2026-12-26_10-00-00", kDigestA),
        manual("2026-12-27_08-00-00"),              automatic("2026-12-22_10-00-00", kDigestB),
        automatic("2026-12-25_10-00-00", kDigestB),
    };
    EXPECT_EQ(automaticSnapshotsBeyondRetention(snapshots, 3),
              (std::vector<std::string>{"2026-12-20_10-00-00", "2026-12-22_10-00-00"}));
    EXPECT_EQ(automaticSnapshotsBeyondRetention(snapshots, 1),
              (std::vector<std::string>{"2026-12-20_10-00-00", "2026-12-22_10-00-00", "2026-12-24_10-00-00",
                                        "2026-12-25_10-00-00"}));
    EXPECT_TRUE(automaticSnapshotsBeyondRetention(snapshots, 5).empty());
}

TEST(SnapshotRetention, ManualSnapshotsNeverCountOrGo)
{
    const std::vector<TimeshiftSnapshot> snapshots = {
        manual("2026-12-01_08-00-00"), manual("2026-12-02_08-00-00"), manual("2026-12-03_08-00-00"),
        manual("2026-12-04_08-00-00"), automatic("2026-12-05_10-00-00", kDigestA),
    };
    EXPECT_TRUE(automaticSnapshotsBeyondRetention(snapshots, 3).empty());
    EXPECT_TRUE(automaticSnapshotsBeyondRetention({}, 3).empty());
}

TEST(SnapshotListing, NewestAutomaticIgnoresManualSnapshots)
{
    const std::vector<TimeshiftSnapshot> snapshots = {
        automatic("2026-12-20_10-00-00", kDigestA),
        automatic("2026-12-24_10-00-00", kDigestB),
        manual("2026-12-27_08-00-00"),
    };
    const auto newest = newestAutomaticSnapshot(snapshots);
    ASSERT_TRUE(newest.has_value());
    EXPECT_EQ(newest->name, "2026-12-24_10-00-00");
    EXPECT_EQ(newest->dpkgStatusDigest, kDigestB);

    EXPECT_FALSE(newestAutomaticSnapshot({manual("2026-12-27_08-00-00")}).has_value());
}

TEST(SnapshotListing, TheCreatedSnapshotIsNewAndRecordsTheDigest)
{
    const std::vector<TimeshiftSnapshot> before = {automatic("2026-12-20_10-00-00", kDigestA),
                                                   manual("2026-12-21_08-00-00")};
    std::vector<TimeshiftSnapshot> after = before;
    after.push_back(automatic("2026-12-26_10-00-00", kDigestA));

    const auto created = createdAutomaticSnapshot(before, after, kDigestA);
    ASSERT_TRUE(created.has_value());
    EXPECT_EQ(created->name, "2026-12-26_10-00-00");

    // An old snapshot of the same state, a new one of another state, or a
    // new manual snapshot is not the one created.
    EXPECT_FALSE(createdAutomaticSnapshot(before, before, kDigestA).has_value());
    EXPECT_FALSE(createdAutomaticSnapshot(before, after, kDigestB).has_value());
    std::vector<TimeshiftSnapshot> manualAdded = before;
    manualAdded.push_back(manual("2026-12-26_10-00-00"));
    EXPECT_FALSE(createdAutomaticSnapshot(before, manualAdded, kDigestA).has_value());
}
