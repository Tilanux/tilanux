// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"
#include "RecoveryConfiguration.h"
#include "Timeshift.h"

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// The last recovery decision, for every user: Software Update reads it to
// explain why a package transaction was refused. Mode 0644 in a root-owned
// 0755 directory; it lives in /run, so it describes this boot only.
//
// The PackageKit client reads it too (tilanux/packagekit/RecoveryRefusal.h,
// in the SystemServices framework), as a client of this component; the
// format below is the contract between them, so change both together.
inline constexpr char kRecoveryStatusPath[] = "/run/tilanux-recovery/status.json";

// A larger file is not one this component wrote.
inline constexpr std::size_t kMaximumRecoveryStatusBytes = 1024 * 1024;

// What a transaction hook record's decision is when the hook refused the
// transaction, and when an administrator's per-invocation override let it
// proceed without a snapshot. The other decisions are the names of
// SnapshotDecision and, for `enable` and `disable`, of the protection state.
inline constexpr char kRefusedDecision[] = "refused";
inline constexpr char kUnprotectedDecision[] = "unprotected";

struct RecoveryStatusRecord
{
    // Absent when the recovery configuration could not be read, so the
    // state is unknown; the file then says "unknown".
    std::optional<ProtectionState> state = ProtectionState::Disabled;
    // What the operation that wrote the record decided, one word.
    std::string decision;
    std::string reason;
    // To the second, as the file records it.
    std::chrono::system_clock::time_point time;
    // The retained snapshots, when the operation listed them; absent
    // otherwise, which is not the same as none.
    std::optional<std::vector<TimeshiftSnapshot>> snapshots;

    bool operator==(const RecoveryStatusRecord&) const = default;
};

// The record as a JSON object: state (enabled, unavailable, disabled or
// unknown), decision, reason, timestamp (UTC, ISO 8601, to the second:
// 2026-12-26T12:00:00Z) and, when listed, snapshots (name, kind,
// description). Text that is not valid UTF-8 is replaced, so the file is
// always valid JSON.
std::string serializeRecoveryStatus(const RecoveryStatusRecord& record);
// The timestamp's form; empty if the time cannot be represented.
std::string utcTimestamp(std::chrono::system_clock::time_point time);
Status writeRecoveryStatus(const RecoveryStatusRecord& record, const std::string& path = kRecoveryStatusPath);

// Reads a record strictly: an object with those members and no other, each
// of its type and form, a known state, and snapshots whose kind agrees
// with their description's automatic marker. A snapshot's tags are not
// recorded and stay empty. Anything else is a failure.
Outcome<RecoveryStatusRecord> parseRecoveryStatus(std::string_view text);

// The record at `path`; none when there is no file, as before anything
// recorded a decision in this boot. A file that is not a regular file, is
// larger than kMaximumRecoveryStatusBytes or does not parse is a failure.
Outcome<std::optional<RecoveryStatusRecord>> readRecoveryStatus(const std::string& path = kRecoveryStatusPath);

} // namespace tilanux::recovery
