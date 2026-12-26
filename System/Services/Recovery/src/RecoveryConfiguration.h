// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tilanux::recovery {

// The administrator-facing recovery configuration. Only tilanux-recovery
// writes it; the APT transaction hook reads it to decide whether a
// transaction is protected. Root-owned, mode 0644: its state is not a
// secret, and unprivileged clients may show it.
inline constexpr char kRecoveryConfigurationPath[] = "/etc/tilanux/recovery.conf";

// Whether recovery protection applies to this system.
enum class ProtectionState {
    Enabled,     // Timeshift is configured and transactions are protected
    Unavailable, // the storage layout cannot support protection; see the reason
    Disabled,    // never enabled, or turned off by the administrator
};

std::string_view protectionStateName(ProtectionState state);
std::optional<ProtectionState> protectionStateFromName(std::string_view name);

// The automatic snapshots retained after a new one is created.
inline constexpr int kDefaultKeepAutomatic = 3;
// The free space the root file system must keep for a snapshot to be
// attempted: a snapshot shares its data with the live system, but every
// file a package transaction rewrites afterwards takes new space.
inline constexpr std::uint64_t kDefaultMinFreeBytes = 4ULL * 1024 * 1024 * 1024;

struct RecoveryConfiguration
{
    ProtectionState state = ProtectionState::Disabled;
    // One line explaining the state, shown by `tilanux-recovery status`.
    std::string reason = "Recovery protection has not been enabled.";
    std::uint64_t minFreeBytes = kDefaultMinFreeBytes;
    int keepAutomatic = kDefaultKeepAutomatic;

    bool enabled() const { return state == ProtectionState::Enabled; }
    bool operator==(const RecoveryConfiguration&) const = default;
};

// The text form: "key=value" lines, '#' comments and blank lines. Every key
// of the model (enabled, state, reason, min_free_bytes, keep_automatic) must
// appear exactly once, `enabled` must agree with `state`, and no other key
// is accepted, so a typing error is reported instead of silently ignored.
Outcome<RecoveryConfiguration> parseRecoveryConfiguration(std::string_view text);
std::string serializeRecoveryConfiguration(const RecoveryConfiguration& configuration);

// The configuration at `path`. An absent file is the default configuration
// (protection disabled): a system that received the component by upgrade
// stays unprotected until an administrator enables it. A file that exists
// but cannot be read or parsed is a failure.
Outcome<RecoveryConfiguration> readRecoveryConfiguration(const std::string& path = kRecoveryConfigurationPath);
Status writeRecoveryConfiguration(const RecoveryConfiguration& configuration,
                                  const std::string& path = kRecoveryConfigurationPath);

// `text` as a value that fits one line of the configuration or the status
// file: control characters are dropped, and it is cut to a bounded length.
std::string singleLine(std::string_view text);

} // namespace tilanux::recovery
