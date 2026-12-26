// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"
#include "RecoveryConfiguration.h"
#include "Timeshift.h"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace tilanux::recovery {

// The last recovery decision, for every user: Software Update reads it to
// explain why a package transaction was refused. Mode 0644 in a root-owned
// 0755 directory; it lives in /run, so it describes this boot only.
inline constexpr char kRecoveryStatusPath[] = "/run/tilanux-recovery/status.json";

struct RecoveryStatusRecord
{
    ProtectionState state = ProtectionState::Disabled;
    // What the operation that wrote the record decided, one word.
    std::string decision;
    std::string reason;
    std::chrono::system_clock::time_point time;
    // The retained snapshots, when the operation listed them; absent
    // otherwise, which is not the same as none.
    std::optional<std::vector<TimeshiftSnapshot>> snapshots;
};

// The record as a JSON object: state, decision, reason, timestamp (UTC,
// ISO 8601) and, when listed, snapshots (name, kind, description). Text
// that is not valid UTF-8 is replaced, so the file is always valid JSON.
std::string serializeRecoveryStatus(const RecoveryStatusRecord& record);
Status writeRecoveryStatus(const RecoveryStatusRecord& record, const std::string& path = kRecoveryStatusPath);

} // namespace tilanux::recovery
