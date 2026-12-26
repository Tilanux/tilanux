// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Timeshift.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// What the transaction hook knows about a package transaction when it
// decides whether to take an automatic snapshot.
struct SnapshotConditions
{
    bool protectionEnabled = false;
    // APT is about to act on at least one package. APT starts the hook only
    // when it runs dpkg, so an index refresh never reaches it; a run for
    // nothing but pending triggers passes no action and changes no package.
    bool changesPackages = false;
    // dpkg changes the running system, not a chroot or another root.
    bool targetsRunningSystem = false;
    bool setupPending = false;
    // The running root is the @ subvolume, not a booted snapshot, in the
    // layout `enable` accepted.
    bool rootIsAtSubvolume = false;
    // The SHA-256 of the dpkg status database now, and the one the newest
    // automatic snapshot recorded; none when there is no automatic snapshot.
    std::string currentDigest;
    std::optional<std::string> newestAutomaticDigest;

    bool operator==(const SnapshotConditions&) const = default;
};

enum class SnapshotDecision {
    Snapshot,        // take one automatic snapshot before dpkg runs
    ProtectionOff,   // protection is disabled or unavailable
    NoPackageChange, // the transaction changes no package
    OtherRoot,       // the transaction changes a chroot or another root
    SetupPending,    // first-boot setup has not completed
    NotAtSubvolume,  // the running root cannot be snapshotted as the system
    AlreadyCaptured, // the newest automatic snapshot holds this package state
};

// The rule, in this order: a snapshot is taken only when protection is
// enabled, the transaction changes packages, it targets the running system,
// setup is not pending, the root is @, and the current digest differs from
// the newest automatic snapshot's; otherwise the first condition that does
// not hold is the decision. It is a conjunction, so a condition that fails
// decides whatever the later ones are: the hook establishes the conditions
// in this order and stops at the first decision that is not Snapshot.
SnapshotDecision decideSnapshot(const SnapshotConditions& conditions);
std::string_view snapshotDecisionName(SnapshotDecision decision);

// The newest automatic snapshot of `snapshots`, or none. Timeshift names a
// snapshot by its local creation time (YYYY-MM-DD_HH-MM-SS), so names order
// snapshots by age whatever order they are listed in, except across a
// backward step of the local clock (the end of daylight saving time, a time
// zone change).
std::optional<TimeshiftSnapshot> newestAutomaticSnapshot(const std::vector<TimeshiftSnapshot>& snapshots);

// The names of the automatic snapshots to delete so that only the
// `keepAutomatic` newest (by name, as above) remain, oldest first. A manual
// snapshot is never selected and does not count against the limit.
std::vector<std::string> automaticSnapshotsBeyondRetention(const std::vector<TimeshiftSnapshot>& snapshots,
                                                           std::size_t keepAutomatic);

// The snapshot a successful `timeshift --create` added: the newest
// automatic snapshot of `after` that records `digest` and is not in
// `before`. None when the listing shows no such snapshot, whatever
// Timeshift's exit status said.
std::optional<TimeshiftSnapshot> createdAutomaticSnapshot(const std::vector<TimeshiftSnapshot>& before,
                                                          const std::vector<TimeshiftSnapshot>& after,
                                                          std::string_view digest);

} // namespace tilanux::recovery
