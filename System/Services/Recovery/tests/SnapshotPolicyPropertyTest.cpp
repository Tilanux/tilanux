// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// Property-based checks for the transaction hook's pure rules, mapping
// one-to-one to the design's correctness properties:
//   Property 9   Snapshot deduplication decision.
//   Property 10  Snapshot retention.
// Each oracle restates the documented rule independently of the code under
// test. RapidCheck runs at least 100 generated cases per property (its
// default).
// gtest first: rapidcheck/gtest.h expands gtest's FAIL() and names ::testing::
// at its own definition point.
#include <gtest/gtest.h>
#include <rapidcheck/gtest.h>

#include "SnapshotPolicy.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace tilanux::recovery;

namespace {

// The retention the design states: the three newest automatic snapshots.
constexpr std::size_t kKeptAutomatic = 3;

// A dpkg status SHA-256: 64 lowercase hexadecimal digits, drawn from a
// small pool as well, so the current and the newest automatic digest are
// often equal.
rc::Gen<std::string> digest()
{
    return rc::gen::oneOf(
        rc::gen::elementOf(std::vector<std::string>{std::string(64, 'a'), std::string(64, 'b'), std::string(64, 'c')}),
        rc::gen::container<std::string>(64, rc::gen::elementOf(std::string("0123456789abcdef"))));
}

// A Timeshift snapshot name, its local creation time: YYYY-MM-DD_HH-MM-SS.
rc::Gen<std::string> snapshotName()
{
    return rc::gen::apply(
        [](int year, int month, int day, int hour, int minute, int second) {
            char name[32];
            std::snprintf(name, sizeof name, "%04d-%02d-%02d_%02d-%02d-%02d", year, month, day, hour, minute,
                          second);
            return std::string(name);
        },
        rc::gen::inRange(2026, 2031), rc::gen::inRange(1, 13), rc::gen::inRange(1, 29), rc::gen::inRange(0, 24),
        rc::gen::inRange(0, 60), rc::gen::inRange(0, 60));
}

// A listing as Timeshift gives it: distinct names in any order, each
// snapshot automatic (with the digest its marker records) or manual.
rc::Gen<std::vector<TimeshiftSnapshot>> listing()
{
    const auto distinctNames = rc::gen::unique<std::vector<std::string>>(snapshotName());
    return rc::gen::mapcat(distinctNames, [](std::vector<std::string> names) {
        return rc::gen::map(
            rc::gen::container<std::vector<std::pair<bool, std::string>>>(
                names.size(), rc::gen::pair(rc::gen::arbitrary<bool>(), digest())),
            [names](const std::vector<std::pair<bool, std::string>>& kinds) {
                std::vector<TimeshiftSnapshot> snapshots;
                for (std::size_t i = 0; i < names.size(); ++i) {
                    const auto& [automatic, dpkgDigest] = kinds[i];
                    if (automatic)
                        snapshots.push_back({names[i], {"O"}, automaticSnapshotDescription(dpkgDigest),
                                             SnapshotKind::Automatic, dpkgDigest});
                    else
                        snapshots.push_back({names[i], {"O"}, "before a kernel test", SnapshotKind::Manual, ""});
                }
                return snapshots;
            });
    });
}

} // namespace

// Property 9: the hook decides to snapshot only when protection is enabled,
// the transaction changes packages (not index-only), it targets the running
// system (not a chroot), setup is not pending, the root is @, and the
// current digest differs from the newest automatic snapshot's.
// **Validates: Requirements 21.1, 21.3, 21.5, 21.7**
RC_GTEST_PROP(SnapshotDecisionProperty, SnapshotsExactlyWhenEveryConditionHolds, ())
{
    SnapshotConditions conditions;
    conditions.protectionEnabled = *rc::gen::arbitrary<bool>();
    conditions.changesPackages = *rc::gen::arbitrary<bool>();
    conditions.targetsRunningSystem = *rc::gen::arbitrary<bool>();
    conditions.setupPending = *rc::gen::arbitrary<bool>();
    conditions.rootIsAtSubvolume = *rc::gen::arbitrary<bool>();
    conditions.currentDigest = *digest();
    if (*rc::gen::arbitrary<bool>())
        conditions.newestAutomaticDigest = *digest();

    const bool newState =
        !conditions.newestAutomaticDigest || *conditions.newestAutomaticDigest != conditions.currentDigest;
    const bool expected = conditions.protectionEnabled && conditions.changesPackages
        && conditions.targetsRunningSystem && !conditions.setupPending && conditions.rootIsAtSubvolume && newState;

    RC_ASSERT((decideSnapshot(conditions) == SnapshotDecision::Snapshot) == expected);
}

// Property 10: after pruning, at most three automatic snapshots remain, the
// three newest, and no manual snapshot is ever selected for deletion.
// **Validates: Requirements 21.9, 21.10**
RC_GTEST_PROP(SnapshotRetentionProperty, KeepsTheThreeNewestAutomaticAndNeverAManual, ())
{
    const std::vector<TimeshiftSnapshot> snapshots = *listing();
    const std::vector<std::string> deleted = automaticSnapshotsBeyondRetention(snapshots, kKeptAutomatic);

    // Names order snapshots by age; the newest automatic ones are kept.
    std::vector<std::string> automaticNewestFirst;
    std::set<std::string> manual;
    for (const TimeshiftSnapshot& snapshot : snapshots) {
        if (snapshot.kind == SnapshotKind::Automatic)
            automaticNewestFirst.push_back(snapshot.name);
        else
            manual.insert(snapshot.name);
    }
    std::sort(automaticNewestFirst.begin(), automaticNewestFirst.end(), std::greater<>());
    const std::size_t kept = std::min(kKeptAutomatic, automaticNewestFirst.size());
    const std::set<std::string> expectedKept(automaticNewestFirst.begin(), automaticNewestFirst.begin() + kept);
    const std::set<std::string> expectedDeleted(automaticNewestFirst.begin() + kept, automaticNewestFirst.end());

    const std::set<std::string> deletedSet(deleted.begin(), deleted.end());
    RC_ASSERT(deletedSet.size() == deleted.size());
    RC_ASSERT(deletedSet == expectedDeleted);
    for (const std::string& name : deleted)
        RC_ASSERT(!manual.contains(name));

    std::set<std::string> remainingAutomatic;
    for (const std::string& name : automaticNewestFirst) {
        if (!deletedSet.contains(name))
            remainingAutomatic.insert(name);
    }
    RC_ASSERT(remainingAutomatic.size() <= kKeptAutomatic);
    RC_ASSERT(remainingAutomatic == expectedKept);
}
