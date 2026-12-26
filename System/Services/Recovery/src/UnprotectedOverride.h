// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "AptHookPayload.h"
#include "Outcome.h"

#include <string_view>

namespace tilanux::recovery {

// The administrator's override for one APT invocation:
//   apt -o Tilanux::Recovery::AllowUnprotected=true <command>
// It lets a transaction that recovery protection would stop only because
// the snapshot cannot be taken proceed without one; the transaction hook
// logs it as unprotected. It is read from APT's hook information, which
// carries the invocation's whole configuration, and is honoured only when
// APT's configuration files do not set it, so it never becomes a standing
// setting that disables protection for every package change.
inline constexpr char kAllowUnprotectedOption[] = "Tilanux::Recovery::AllowUnprotected";

enum class UnprotectedOverride {
    NotRequested,
    Requested,
};

// From the invocation's configuration: absent or exactly "false" is
// NotRequested and exactly "true" is Requested. Any other value, APT's own
// spellings of a boolean ("yes", "1", "True") among them, is a failure:
// the administrator's intent is not certain.
Outcome<UnprotectedOverride> unprotectedOverride(const AptHookPayload& payload);

// apt-config(8) reads APT's configuration files (/etc/apt/apt.conf and
// /etc/apt/apt.conf.d) as APT does, and nothing of the invocation that
// started the hook: neither its -o options nor, since it runs with
// runCommand's fixed environment, an APT_CONFIG file. It changes nothing.
inline constexpr char kAptConfigProgram[] = "/usr/bin/apt-config";

// Whether APT's configuration files set the override, by
// `apt-config shell <variable> Tilanux::Recovery::AllowUnprotected`.
Outcome<bool> unprotectedOverrideInAptConfigurationFiles();

// What that command printed: nothing when the files do not set the option,
// and one line `<variable>='<value>'` when they do. Anything else is a
// failure.
Outcome<bool> parseAptConfigShellOutput(std::string_view output);

} // namespace tilanux::recovery
