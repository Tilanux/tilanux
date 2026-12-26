// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "UnprotectedOverride.h"

#include "CommandRunner.h"
#include "RecoveryConfiguration.h"

#include <chrono>
#include <string>

namespace tilanux::recovery {
namespace {

// The shell variable apt-config shell assigns.
constexpr char kShellVariable[] = "ALLOW_UNPROTECTED";
// apt-config reads a few small files; this only detects one that hangs.
constexpr std::chrono::seconds kAptConfigDeadline{30};

} // namespace

Outcome<UnprotectedOverride> unprotectedOverride(const AptHookPayload& payload)
{
    const std::optional<std::string> value = payload.option(kAllowUnprotectedOption);
    if (!value || *value == "false")
        return UnprotectedOverride::NotRequested;
    if (*value == "true")
        return UnprotectedOverride::Requested;
    return Failure{std::string(kAllowUnprotectedOption) + " is set to \"" + singleLine(*value)
                   + "\"; it must be exactly true or false."};
}

Outcome<bool> parseAptConfigShellOutput(std::string_view output)
{
    if (output.empty())
        return false;
    // apt-config writes the value between single quotes, each quote in it
    // as '\'', and ends the line.
    const std::string prefix = std::string(kShellVariable) + "='";
    if (!output.starts_with(prefix) || !output.ends_with("'\n") || output.size() < prefix.size() + 2)
        return Failure{"apt-config printed something other than one assignment"};
    const std::string_view value = output.substr(prefix.size(), output.size() - prefix.size() - 2);
    if (value.find('\n') != std::string_view::npos)
        return Failure{"apt-config printed something other than one assignment"};
    return true;
}

Outcome<bool> unprotectedOverrideInAptConfigurationFiles()
{
    const auto run = runCommand(kAptConfigProgram, {"shell", kShellVariable, kAllowUnprotectedOption},
                                kAptConfigDeadline);
    if (!run)
        return Failure{run.error()};
    if (!run.value().succeeded())
        return Failure{describeCommandFailure("apt-config", run.value())};
    return parseAptConfigShellOutput(run.value().output);
}

} // namespace tilanux::recovery
