// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "SnapshotPolicy.h"

#include <algorithm>

namespace tilanux::recovery {
namespace {

std::vector<const TimeshiftSnapshot*> automaticNewestFirst(const std::vector<TimeshiftSnapshot>& snapshots)
{
    std::vector<const TimeshiftSnapshot*> automatic;
    for (const TimeshiftSnapshot& snapshot : snapshots) {
        if (snapshot.kind == SnapshotKind::Automatic)
            automatic.push_back(&snapshot);
    }
    std::stable_sort(automatic.begin(), automatic.end(),
                     [](const TimeshiftSnapshot* a, const TimeshiftSnapshot* b) { return a->name > b->name; });
    return automatic;
}

} // namespace

SnapshotDecision decideSnapshot(const SnapshotConditions& conditions)
{
    if (!conditions.protectionEnabled)
        return SnapshotDecision::ProtectionOff;
    if (!conditions.changesPackages)
        return SnapshotDecision::NoPackageChange;
    if (!conditions.targetsRunningSystem)
        return SnapshotDecision::OtherRoot;
    if (conditions.setupPending)
        return SnapshotDecision::SetupPending;
    if (!conditions.rootIsAtSubvolume)
        return SnapshotDecision::NotAtSubvolume;
    if (conditions.newestAutomaticDigest && *conditions.newestAutomaticDigest == conditions.currentDigest)
        return SnapshotDecision::AlreadyCaptured;
    return SnapshotDecision::Snapshot;
}

std::string_view snapshotDecisionName(SnapshotDecision decision)
{
    switch (decision) {
    case SnapshotDecision::Snapshot:
        return "snapshot";
    case SnapshotDecision::ProtectionOff:
        return "protection-off";
    case SnapshotDecision::NoPackageChange:
        return "no-package-change";
    case SnapshotDecision::OtherRoot:
        return "other-root";
    case SnapshotDecision::SetupPending:
        return "setup-pending";
    case SnapshotDecision::NotAtSubvolume:
        return "not-at-subvolume";
    case SnapshotDecision::AlreadyCaptured:
        return "already-captured";
    }
    return "unknown";
}

std::optional<TimeshiftSnapshot> newestAutomaticSnapshot(const std::vector<TimeshiftSnapshot>& snapshots)
{
    const std::vector<const TimeshiftSnapshot*> automatic = automaticNewestFirst(snapshots);
    if (automatic.empty())
        return std::nullopt;
    return *automatic.front();
}

std::vector<std::string> automaticSnapshotsBeyondRetention(const std::vector<TimeshiftSnapshot>& snapshots,
                                                           std::size_t keepAutomatic)
{
    const std::vector<const TimeshiftSnapshot*> automatic = automaticNewestFirst(snapshots);
    std::vector<std::string> beyond;
    // Oldest first, down to the newest `keepAutomatic`, which stay.
    for (std::size_t i = automatic.size(); i > keepAutomatic; --i)
        beyond.push_back(automatic[i - 1]->name);
    return beyond;
}

std::optional<TimeshiftSnapshot> createdAutomaticSnapshot(const std::vector<TimeshiftSnapshot>& before,
                                                          const std::vector<TimeshiftSnapshot>& after,
                                                          std::string_view digest)
{
    for (const TimeshiftSnapshot* snapshot : automaticNewestFirst(after)) {
        if (snapshot->dpkgStatusDigest != digest)
            continue;
        const bool existed = std::any_of(before.begin(), before.end(), [snapshot](const TimeshiftSnapshot& old) {
            return old.name == snapshot->name;
        });
        if (!existed)
            return *snapshot;
    }
    return std::nullopt;
}

} // namespace tilanux::recovery
