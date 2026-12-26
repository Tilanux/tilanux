// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "TransactionHook.h"

#include "AptHookPayload.h"
#include "DpkgStatus.h"
#include "RecoveryConfiguration.h"
#include "RecoveryLock.h"
#include "RecoveryStatus.h"
#include "SnapshotMenu.h"
#include "SnapshotPolicy.h"
#include "SystemLayout.h"
#include "Timeshift.h"
#include "TransactionTarget.h"

#include "SetupState.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace tilanux::recovery {
namespace {

constexpr char kHookInformationVariable[] = "APT_HOOK_INFO_FD";

// The descriptor APT writes the hook information to; it names it in
// APT_HOOK_INFO_FD for every Pre-Install-Pkgs command it starts.
Outcome<int> hookInformationDescriptor()
{
    const char* value = std::getenv(kHookInformationVariable);
    if (!value)
        return Failure{std::string(kHookInformationVariable)
                       + " is not set: \"snapshot\" is run by APT as its DPkg::Pre-Install-Pkgs hook"};
    const std::string_view text(value);
    int fd = -1;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), fd);
    if (text.empty() || error != std::errc{} || end != text.data() + text.size() || fd < 0)
        return Failure{std::string(kHookInformationVariable) + " is not a file descriptor number"};
    return fd;
}

std::string joinLines(const std::vector<std::string>& lines)
{
    std::string text;
    for (const std::string& line : lines) {
        if (line.empty())
            continue;
        if (!text.empty())
            text += "\n";
        text += line;
    }
    return text;
}

// Records a conclusion reached on a protected system for every user:
// Software Update reads the reason of a refusal. A record that cannot be
// written is reported with the conclusion and does not change it.
std::string recordConclusion(const std::string& decision, const std::string& reason,
                             std::optional<std::vector<TimeshiftSnapshot>> snapshots)
{
    RecoveryStatusRecord record;
    record.state = ProtectionState::Enabled;
    record.decision = decision;
    record.reason = reason;
    record.time = std::chrono::system_clock::now();
    record.snapshots = std::move(snapshots);
    if (const auto written = writeRecoveryStatus(record); !written)
        return "The recovery status file could not be written: " + written.error();
    return {};
}

// `reason` is one or more complete sentences.
HookResult refuse(const std::string& reason)
{
    return {HookVerdict::Refuse,
            joinLines({"Recovery protection is enabled, but this package change cannot be protected. " + reason
                           + " APT stops before dpkg changes any package.",
                       recordConclusion("refused", reason, std::nullopt)})};
}

// A decision other than Snapshot. Running from anything but @ on a
// protected system refuses: the change could not be rolled back. Every
// other one lets the transaction proceed without a snapshot.
HookResult concludeWithoutSnapshot(SnapshotDecision decision, const std::string& reason,
                                   std::optional<std::vector<TimeshiftSnapshot>> snapshots = std::nullopt)
{
    switch (decision) {
    case SnapshotDecision::NotAtSubvolume:
        return refuse(reason);
    case SnapshotDecision::Snapshot:
        // The caller takes the snapshot; reaching this is a defect, and a
        // defect must not let a protected change through.
        return refuse("The transaction hook reached a snapshot decision without taking the snapshot.");
    case SnapshotDecision::ProtectionOff:
    case SnapshotDecision::NoPackageChange:
    case SnapshotDecision::OtherRoot:
    case SnapshotDecision::SetupPending:
    case SnapshotDecision::AlreadyCaptured:
        break;
    }
    const std::string announcement =
        decision == SnapshotDecision::NoPackageChange ? std::string() : "No snapshot before this package change: " + reason;
    return {HookVerdict::Proceed,
            joinLines({announcement,
                       recordConclusion(std::string(snapshotDecisionName(decision)), reason, std::move(snapshots))})};
}

bool listed(const std::vector<TimeshiftSnapshot>& snapshots, const std::string& name)
{
    return std::any_of(snapshots.begin(), snapshots.end(),
                       [&name](const TimeshiftSnapshot& snapshot) { return snapshot.name == name; });
}

// Takes the automatic snapshot of the package state `digest`, confirms it,
// prunes the automatic snapshots beyond the configured number and
// regenerates the snapshot menu. Only a snapshot that is not confirmed
// refuses the transaction; with the snapshot confirmed, the transaction is
// protected, and a pruning or menu failure is reported with it.
HookResult takeSnapshot(const RecoveryConfiguration& configuration, const std::string& digest,
                        const std::vector<TimeshiftSnapshot>& before)
{
    if (const auto created = createTimeshiftSnapshot(automaticSnapshotDescription(digest)); !created)
        return refuse("Timeshift did not take the snapshot (" + created.error() + ").");
    auto after = listTimeshiftSnapshots();
    if (!after)
        return refuse("Timeshift reported a new snapshot, but the snapshot list cannot be read to confirm it ("
                      + after.error() + ").");
    const std::optional<TimeshiftSnapshot> snapshot = createdAutomaticSnapshot(before, after.value(), digest);
    if (!snapshot)
        return refuse("Timeshift exited successfully, but it lists no new automatic snapshot of the current "
                      "package state.");

    std::vector<std::string> problems;
    std::vector<TimeshiftSnapshot> retained = std::move(after).value();

    // Timeshift names snapshots by local time, so after the local clock went
    // back (the end of daylight saving time, a time zone change) the new
    // snapshot can sort before older ones. It protects this transaction and
    // is never pruned by it.
    std::vector<std::string> beyond =
        automaticSnapshotsBeyondRetention(retained, static_cast<std::size_t>(configuration.keepAutomatic));
    std::erase(beyond, snapshot->name);

    std::set<std::string> failedDeletions;
    for (const std::string& name : beyond) {
        if (const auto deleted = deleteTimeshiftSnapshot(name); !deleted) {
            problems.push_back(deleted.error());
            failedDeletions.insert(name);
        }
    }
    if (!beyond.empty()) {
        // Timeshift exits 0 for a snapshot it found but failed to remove.
        auto relisted = listTimeshiftSnapshots();
        if (!relisted) {
            problems.push_back("cannot confirm which old automatic snapshots were deleted: " + relisted.error());
        } else {
            retained = std::move(relisted).value();
            for (const std::string& name : beyond) {
                if (!failedDeletions.contains(name) && listed(retained, name))
                    problems.push_back("Timeshift reported deleting the automatic snapshot " + name
                                       + ", but it is still listed");
            }
        }
    }

    if (const auto menu = regenerateSnapshotMenu(); !menu)
        problems.push_back(menu.error() + "; the boot menu may not offer the snapshot " + snapshot->name);

    std::string reason = "Took the automatic snapshot " + snapshot->name + " before this package change.";
    std::vector<std::string> lines{"Took the Timeshift snapshot " + snapshot->name
                                   + " of the system before this package change."};
    for (const std::string& problem : problems) {
        reason += " Warning: " + problem + ".";
        lines.push_back("Warning: " + problem + ".");
    }
    lines.push_back(recordConclusion(std::string(snapshotDecisionName(SnapshotDecision::Snapshot)), reason,
                                     std::move(retained)));
    return {HookVerdict::Proceed, joinLines(lines)};
}

} // namespace

Outcome<bool> setupPending(const std::string& path)
{
    // SetupState owns what "pending" means. Its isPending() answers false
    // for every failure of its presence check, not only for an absent file,
    // so a false answer is confirmed here: only ENOENT means not pending.
    if (setup::SetupState(path).isPending())
        return true;
    if (::access(path.c_str(), F_OK) == 0)
        return true;
    const int error = errno;
    if (error == ENOENT)
        return false;
    return Failure{"Cannot tell whether first-boot setup is pending: " + singleLine(path) + ": "
                   + std::strerror(error) + "."};
}

HookResult runTransactionHook()
{
    const auto fd = hookInformationDescriptor();
    if (!fd)
        return {HookVerdict::Refuse, fd.error()};

    // Without the lock: a system without protection takes nothing more from
    // the hook. An enabled (or unreadable) configuration is read again under
    // the lock, which `enable` and `disable` hold while they change it.
    const auto unlocked = readRecoveryConfiguration();
    if (unlocked && !unlocked.value().enabled())
        return {HookVerdict::Proceed, {}};

    // Before the lock, so APT is never left writing to a hook that waits.
    const auto information = readAptHookInformation(fd.value());

    const auto lock = RecoveryLock::acquire();
    if (!lock) {
        const std::string reason = "The recovery lock cannot be taken (" + lock.error() + ").";
        if (unlocked)
            return refuse(reason);
        return {HookVerdict::Refuse, "Whether this package change must be protected is unknown. " + reason
                                         + " APT stops before dpkg changes any package."};
    }

    const auto configuration = readRecoveryConfiguration();
    if (!configuration)
        // The state is unknown, so the status file cannot state it.
        return {HookVerdict::Refuse, "The recovery configuration cannot be read (" + configuration.error()
                                         + "), so whether this package change must be protected is unknown. "
                                           "APT stops before dpkg changes any package."};

    // The conditions in decideSnapshot's order. Each is established only
    // when every earlier one holds, and the first that does not decides.
    SnapshotConditions conditions;
    conditions.protectionEnabled = configuration.value().enabled();
    if (!conditions.protectionEnabled)
        return {HookVerdict::Proceed, {}};

    if (!information)
        return refuse("APT's hook information cannot be read (" + information.error() + ").");
    const auto payload = parseAptHookPayload(information.value());
    if (!payload)
        return refuse("APT's hook information is not in the form APT writes (" + payload.error() + ").");
    conditions.changesPackages = !payload.value().actions.empty();
    if (!conditions.changesPackages)
        return concludeWithoutSnapshot(decideSnapshot(conditions), "APT runs dpkg for no package.");

    const auto target = assessTransactionTarget(payload.value(), dpkgEnvironment(), identifyFile);
    if (!target)
        return refuse("Whether this package change targets the running system cannot be determined ("
                      + target.error() + ").");
    conditions.targetsRunningSystem = target.value().target == TransactionTarget::RunningSystem;
    if (!conditions.targetsRunningSystem)
        return concludeWithoutSnapshot(decideSnapshot(conditions), target.value().reason);

    const auto pending = setupPending(setup::kDefaultSetupStatePath);
    if (!pending)
        return refuse(pending.error());
    conditions.setupPending = pending.value();
    if (conditions.setupPending)
        return concludeWithoutSnapshot(decideSnapshot(conditions), "First-boot setup has not completed.");

    const auto layout = inspectSystemLayout();
    if (!layout)
        return refuse("The storage layout cannot be inspected (" + layout.error() + ").");
    conditions.rootIsAtSubvolume = layout.value().assessment.support == LayoutSupport::Supported;
    if (!conditions.rootIsAtSubvolume)
        return concludeWithoutSnapshot(decideSnapshot(conditions), layout.value().assessment.reason);

    const auto digest = dpkgStatusDigest();
    if (!digest)
        return refuse("The package state cannot be read (" + digest.error() + ").");
    const auto before = listTimeshiftSnapshots();
    if (!before)
        return refuse("The snapshots cannot be listed (" + before.error() + ").");
    conditions.currentDigest = digest.value();
    const std::optional<TimeshiftSnapshot> newest = newestAutomaticSnapshot(before.value());
    if (newest)
        conditions.newestAutomaticDigest = newest->dpkgStatusDigest;

    // Every earlier condition holds, so only the digest decides.
    switch (const SnapshotDecision decision = decideSnapshot(conditions)) {
    case SnapshotDecision::Snapshot:
        return takeSnapshot(configuration.value(), digest.value(), before.value());
    case SnapshotDecision::AlreadyCaptured:
        // AlreadyCaptured needs a newest automatic snapshot.
        return concludeWithoutSnapshot(decision,
                                       "The automatic snapshot " + newest->name
                                           + " already holds the current package state.",
                                       before.value());
    case SnapshotDecision::ProtectionOff:
    case SnapshotDecision::NoPackageChange:
    case SnapshotDecision::OtherRoot:
    case SnapshotDecision::SetupPending:
    case SnapshotDecision::NotAtSubvolume:
        break;
    }
    return refuse("The snapshot decision contradicts the conditions the transaction hook established.");
}

} // namespace tilanux::recovery
