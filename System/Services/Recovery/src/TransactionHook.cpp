// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "TransactionHook.h"

#include "AptHookPayload.h"
#include "DpkgStatus.h"
#include "RecoveryConfiguration.h"
#include "RecoveryLock.h"
#include "RecoveryStatus.h"
#include "RootFreeSpace.h"
#include "SnapshotMenu.h"
#include "SnapshotPolicy.h"
#include "SystemLayout.h"
#include "Timeshift.h"
#include "TransactionTarget.h"
#include "UnprotectedOverride.h"

#include "SetupState.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <optional>
#include <set>
#include <string_view>
#include <syslog.h>
#include <system_error>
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

// Where a refusal's record begins, so a reader that shows only the record
// (Software Update) says what happened before why.
constexpr char kStoppedPreamble[] = "Recovery protection stopped this package change before any package changed. ";

constexpr char kStopsBeforeDpkg[] = " APT stops before dpkg changes any package.";

// Records a conclusion for every user: Software Update reads the reason of
// a refusal. `state` is absent when the configuration could not be read.
// A record that cannot be written is reported with the conclusion and
// does not change it.
std::string recordConclusion(const SnapshotOperations& operations, std::optional<ProtectionState> state,
                             const std::string& decision, const std::string& reason,
                             std::optional<std::vector<TimeshiftSnapshot>> snapshots)
{
    RecoveryStatusRecord record;
    record.state = state;
    record.decision = decision;
    record.reason = reason;
    record.time = std::chrono::system_clock::now();
    record.snapshots = std::move(snapshots);
    if (const auto written = writeRecoveryStatus(record, operations.statusPath); !written)
        return "The recovery status file could not be written: " + written.error();
    return {};
}

std::string recordConclusion(const SnapshotOperations& operations, const std::string& decision,
                             const std::string& reason, std::optional<std::vector<TimeshiftSnapshot>> snapshots)
{
    return recordConclusion(operations, ProtectionState::Enabled, decision, reason, std::move(snapshots));
}

// Refuses on a protected system. `reason` is one or more complete
// sentences; `advice` is for APT's terminal only, not for the record.
HookResult refuse(const SnapshotOperations& operations, const std::string& reason, const std::string& advice = {})
{
    return {HookVerdict::Refuse,
            joinLines({"Recovery protection is enabled, but this package change cannot be protected. " + reason
                           + kStopsBeforeDpkg,
                       advice,
                       recordConclusion(operations, kRefusedDecision, kStoppedPreamble + reason, std::nullopt)})};
}

// Refuses because the recovery configuration cannot be read: whether
// protection is enabled is unknown, and the record says so.
HookResult refuseWithUnknownState(const SnapshotOperations& operations, const std::string& reason)
{
    return {HookVerdict::Refuse,
            joinLines({reason + kStopsBeforeDpkg, recordConclusion(operations, std::nullopt, kRefusedDecision,
                                                                   kStoppedPreamble + reason, std::nullopt)})};
}

// To the journal, which keeps it past this boot; APT's terminal and the
// status file have it too.
void logToJournal(const std::string& message)
{
    ::openlog("tilanux-recovery", LOG_PID, LOG_USER);
    ::syslog(LOG_WARNING, "%s", singleLine(message).c_str());
    ::closelog();
}

// The administrator's override lifted a refusal: the transaction proceeds
// without a snapshot and is logged as unprotected.
HookResult proceedUnprotected(const SnapshotOperations& operations, const std::string& reason)
{
    const std::string what = std::string("Tilanux::Recovery::AllowUnprotected is set for this APT invocation, so ")
        + "this package change proceeds without a confirmed snapshot, unprotected: recovery protection may not be "
          "able to roll it back.";
    const std::string without = "Without the override it would have been stopped: " + reason;
    operations.logWarning(what);
    operations.logWarning(without);
    return {HookVerdict::Proceed,
            joinLines({"Warning: " + what, without,
                       recordConclusion(operations, kUnprotectedDecision,
                                        "This package change proceeded without a confirmed snapshot, unprotected, "
                                        "because "
                                        "Tilanux::Recovery::AllowUnprotected was set for its APT invocation. "
                                            + without,
                                        std::nullopt)})};
}

// A refusal on a protected system once the invocation's override request
// is known; only an overridable one is lifted by it, and only when it
// comes from this invocation alone.
HookResult concludeRefusal(const SnapshotOperations& operations, RefusalKind kind, const std::string& reason,
                           UnprotectedOverride request)
{
    const std::string option = kAllowUnprotectedOption;
    if (!overridable(kind)) {
        // The layout's reason says so itself.
        if (request == UnprotectedOverride::Requested && kind != RefusalKind::UnprotectableLayout)
            return refuse(operations, reason + " " + option + " does not apply when this cannot be established.");
        return refuse(operations, reason);
    }
    if (request == UnprotectedOverride::NotRequested)
        return refuse(operations, reason,
                      "An administrator can let this one package change proceed without a snapshot, unprotected: "
                      "apt -o " + option + "=true ...");

    const auto standing = operations.overrideInAptConfigurationFiles();
    if (!standing)
        return refuse(operations, reason + " " + option + " is set, but whether only for this APT invocation cannot "
                      "be established (" + standing.error() + "), so it is not honoured.");
    if (standing.value())
        return refuse(operations, reason + " " + option + " is set in APT's configuration files, where it would apply "
                      "to every package change, so it is not honoured; it applies only on the command line of one "
                      "APT invocation (apt -o " + option + "=true ...).");
    return proceedUnprotected(operations, reason);
}

// A decision that lets the transaction proceed without a snapshot.
HookResult concludeWithoutSnapshot(const SnapshotOperations& operations, SnapshotDecision decision,
                                   const std::string& reason,
                                   std::optional<std::vector<TimeshiftSnapshot>> snapshots = std::nullopt)
{
    switch (decision) {
    case SnapshotDecision::Snapshot:
    case SnapshotDecision::NotAtSubvolume:
        // The caller takes the snapshot or refuses; reaching this is a
        // defect, and a defect must not let a protected change through.
        return refuse(operations, "The transaction hook concluded " + std::string(snapshotDecisionName(decision))
                      + " without acting on it.");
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
                       recordConclusion(operations, std::string(snapshotDecisionName(decision)), reason,
                                        std::move(snapshots))})};
}

bool listed(const std::vector<TimeshiftSnapshot>& snapshots, const std::string& name)
{
    return std::any_of(snapshots.begin(), snapshots.end(),
                       [&name](const TimeshiftSnapshot& snapshot) { return snapshot.name == name; });
}

// Takes the automatic snapshot of the package state `digest`, confirms it,
// prunes the automatic snapshots beyond the configured number, regenerates
// the snapshot menu and checks that it offers every retained snapshot.
// Only a snapshot that is not confirmed refuses the transaction; with the
// snapshot confirmed, the transaction is protected, and a pruning or menu
// problem is reported with it.
HookResult takeSnapshot(const SnapshotOperations& operations, const SystemLayout& layout, const std::string& digest,
                        const std::vector<TimeshiftSnapshot>& before, std::size_t keepAutomatic,
                        UnprotectedOverride request)
{
    if (const auto created = operations.createSnapshot(automaticSnapshotDescription(digest)); !created)
        return concludeRefusal(operations, RefusalKind::SnapshotUnavailable,
                               "Timeshift did not take the snapshot (" + created.error() + ").", request);
    auto after = operations.listSnapshots();
    if (!after)
        return concludeRefusal(operations, RefusalKind::SnapshotUnavailable,
                               "Timeshift reported a new snapshot, but the snapshot list cannot be read to confirm "
                               "it (" + after.error() + ").",
                               request);
    const std::optional<TimeshiftSnapshot> snapshot = createdAutomaticSnapshot(before, after.value(), digest);
    if (!snapshot)
        return concludeRefusal(operations, RefusalKind::SnapshotUnavailable,
                               "Timeshift exited successfully, but it lists no new automatic snapshot of the current "
                               "package state.",
                               request);

    std::vector<std::string> problems;
    std::vector<TimeshiftSnapshot> retained = std::move(after).value();

    // Timeshift names snapshots by local time, so after the local clock went
    // back (the end of daylight saving time, a time zone change) the new
    // snapshot can sort before older ones. It protects this transaction and
    // is never pruned by it.
    std::vector<std::string> beyond = automaticSnapshotsBeyondRetention(retained, keepAutomatic);
    std::erase(beyond, snapshot->name);

    std::set<std::string> failedDeletions;
    for (const std::string& name : beyond) {
        if (const auto deleted = operations.deleteSnapshot(name); !deleted) {
            problems.push_back(deleted.error());
            failedDeletions.insert(name);
        }
    }
    // Whether `retained` is what Timeshift holds now.
    bool retainedKnown = true;
    if (!beyond.empty()) {
        // Timeshift exits 0 for a snapshot it found but failed to remove.
        auto relisted = operations.listSnapshots();
        if (!relisted) {
            retainedKnown = false;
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

    if (const auto menu = operations.regenerateSnapshotMenu(); !menu) {
        problems.push_back(menu.error() + "; the boot menu may not offer the snapshot " + snapshot->name);
    } else if (!retainedKnown) {
        problems.push_back("the snapshot menu is not checked, since the retained snapshots are not known");
    } else {
        for (std::string& problem : operations.checkSnapshotMenu(layout, retained))
            problems.push_back(std::move(problem));
    }

    std::string reason = "Took the automatic snapshot " + snapshot->name + " before this package change.";
    std::vector<std::string> lines{"Took the Timeshift snapshot " + snapshot->name
                                   + " of the system before this package change."};
    for (const std::string& problem : problems) {
        reason += " Warning: " + problem + ".";
        lines.push_back("Warning: " + problem + ".");
    }
    lines.push_back(recordConclusion(operations, std::string(snapshotDecisionName(SnapshotDecision::Snapshot)),
                                     reason, std::move(retained)));
    return {HookVerdict::Proceed, joinLines(lines)};
}

} // namespace

Outcome<bool> setupPending(const std::string& path)
{
    // SetupState owns what "pending" means, and tells a state it cannot
    // check from an absent one.
    const setup::SetupPresenceStatus status = setup::SetupState(path).presence();
    switch (status.presence()) {
    case setup::SetupPresence::Pending:
        return true;
    case setup::SetupPresence::NotPending:
        return false;
    case setup::SetupPresence::Unknown:
        break;
    }
    return Failure{"Cannot tell whether first-boot setup is pending: " + singleLine(status.message()) + "."};
}

bool overridable(RefusalKind kind)
{
    switch (kind) {
    case RefusalKind::SnapshotUnavailable:
        return true;
    case RefusalKind::Undetermined:
    case RefusalKind::UnprotectableLayout:
        return false;
    }
    return false;
}

std::string unprotectableLayoutReason(const LayoutAssessment& assessment)
{
    const std::string doesNotApply = " Tilanux::Recovery::AllowUnprotected does not apply.";
    switch (assessment.root) {
    case RunningRoot::TimeshiftSnapshot:
        return assessment.reason
            + " Package changes are refused here: they would change the snapshot, not the installed system, and "
              "package scripts could rewrite the boot loader the installed system starts from. Restart into the "
              "installed system, or restore this snapshot with tilanux-recovery restore and restart, then change "
              "packages."
            + doesNotApply;
    case RunningRoot::Other:
        return assessment.reason
            + " Package changes are refused while the root file system is not the @ subvolume recovery protection "
              "snapshots: they could not be rolled back. Restart into the installed system, then change packages."
            + doesNotApply;
    case RunningRoot::AtSubvolume:
        break;
    }
    return assessment.reason
        + " A snapshot of @ would not hold the whole system, so package changes are refused. Run tilanux-recovery "
          "enable to check the layout again, or tilanux-recovery disable to change packages without snapshots."
        + doesNotApply;
}

SnapshotOperations systemSnapshotOperations()
{
    SnapshotOperations operations;
    operations.listSnapshots = [] { return listTimeshiftSnapshots(); };
    operations.createSnapshot = [](std::string_view description) { return createTimeshiftSnapshot(description); };
    operations.deleteSnapshot = [](std::string_view name) { return deleteTimeshiftSnapshot(name); };
    operations.regenerateSnapshotMenu = [] { return regenerateSnapshotMenu(); };
    operations.checkSnapshotMenu = [](const SystemLayout& layout, const std::vector<TimeshiftSnapshot>& snapshots) {
        return checkRunningSnapshotMenu(layout, snapshots);
    };
    operations.overrideInAptConfigurationFiles = [] { return unprotectedOverrideInAptConfigurationFiles(); };
    operations.logWarning = [](const std::string& message) { logToJournal(message); };
    operations.statusPath = kRecoveryStatusPath;
    return operations;
}

HookResult protectTransaction(const SnapshotOperations& operations, const SystemLayout& layout,
                              const std::string& digest, std::size_t keepAutomatic, UnprotectedOverride request)
{
    const auto before = operations.listSnapshots();
    if (!before)
        return concludeRefusal(operations, RefusalKind::SnapshotUnavailable,
                               "The snapshots cannot be listed (" + before.error() + ").", request);

    // The caller established every condition before the digest.
    SnapshotConditions conditions;
    conditions.protectionEnabled = true;
    conditions.changesPackages = true;
    conditions.targetsRunningSystem = true;
    conditions.setupPending = false;
    conditions.rootIsAtSubvolume = true;
    conditions.currentDigest = digest;
    const std::optional<TimeshiftSnapshot> newest = newestAutomaticSnapshot(before.value());
    if (newest)
        conditions.newestAutomaticDigest = newest->dpkgStatusDigest;

    // Only the digest decides.
    switch (const SnapshotDecision decision = decideSnapshot(conditions)) {
    case SnapshotDecision::Snapshot:
        return takeSnapshot(operations, layout, digest, before.value(), keepAutomatic, request);
    case SnapshotDecision::AlreadyCaptured:
        // AlreadyCaptured needs a newest automatic snapshot.
        return concludeWithoutSnapshot(operations, decision,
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
    return refuse(operations, "The snapshot decision contradicts the conditions the transaction hook established.");
}

HookResult runTransactionHook()
{
    const SnapshotOperations system = systemSnapshotOperations();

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
            return refuse(system, reason);
        return refuseWithUnknownState(system, "Whether this package change must be protected is unknown: the "
                                              "recovery configuration cannot be read (" + unlocked.error() + "). "
                                              + reason);
    }

    const auto configuration = readRecoveryConfiguration();
    if (!configuration)
        return refuseWithUnknownState(system, "The recovery configuration cannot be read (" + configuration.error()
                                                  + "), so whether this package change must be protected is unknown.");

    // The conditions in decideSnapshot's order. Each is established only
    // when every earlier one holds, and the first that does not decides;
    // protectTransaction establishes the digest and acts.
    SnapshotConditions conditions;
    conditions.protectionEnabled = configuration.value().enabled();
    if (!conditions.protectionEnabled)
        return {HookVerdict::Proceed, {}};

    if (!information)
        return refuse(system, "APT's hook information cannot be read (" + information.error() + ").");
    const auto payload = parseAptHookPayload(information.value());
    if (!payload)
        return refuse(system, "APT's hook information is not in the form APT writes (" + payload.error() + ").");
    const auto requested = unprotectedOverride(payload.value());
    if (!requested)
        return refuse(system, requested.error());
    const UnprotectedOverride request = requested.value();
    const auto refusal = [&system, request](RefusalKind kind, const std::string& reason) {
        return concludeRefusal(system, kind, reason, request);
    };

    conditions.changesPackages = !payload.value().actions.empty();
    if (!conditions.changesPackages)
        return concludeWithoutSnapshot(system, decideSnapshot(conditions), "APT runs dpkg for no package.");

    const auto target = assessTransactionTarget(payload.value(), dpkgEnvironment(), identifyFile);
    if (!target)
        return refusal(RefusalKind::Undetermined,
                       "Whether this package change targets the running system cannot be determined ("
                           + target.error() + ").");
    conditions.targetsRunningSystem = target.value().target == TransactionTarget::RunningSystem;
    if (!conditions.targetsRunningSystem)
        return concludeWithoutSnapshot(system, decideSnapshot(conditions), target.value().reason);

    const auto pending = setupPending(setup::kDefaultSetupStatePath);
    if (!pending)
        return refusal(RefusalKind::Undetermined, pending.error());
    conditions.setupPending = pending.value();
    if (conditions.setupPending)
        return concludeWithoutSnapshot(system, decideSnapshot(conditions), "First-boot setup has not completed.");

    const auto layout = inspectSystemLayout();
    if (!layout)
        return refusal(RefusalKind::Undetermined, "The storage layout cannot be inspected (" + layout.error() + ").");
    conditions.rootIsAtSubvolume = layout.value().assessment.support == LayoutSupport::Supported;
    if (!conditions.rootIsAtSubvolume)
        return refusal(RefusalKind::UnprotectableLayout, unprotectableLayoutReason(layout.value().assessment));

    // Before the snapshot is attempted, and before the digest decides
    // whether one is needed.
    const auto available = rootFileSystemAvailableBytes();
    if (!available)
        return refusal(RefusalKind::SnapshotUnavailable,
                       "The free space of the root file system cannot be measured (" + available.error() + ").");
    const FreeSpaceAssessment space = assessFreeSpace(available.value(), configuration.value().minFreeBytes);
    if (space.verdict != FreeSpace::Sufficient)
        return refusal(RefusalKind::SnapshotUnavailable, space.reason);

    const auto digest = dpkgStatusDigest();
    if (!digest)
        return refusal(RefusalKind::SnapshotUnavailable, "The package state cannot be read (" + digest.error() + ").");

    // keep_automatic is validated as at least 1 when the configuration is read.
    return protectTransaction(system, layout.value(), digest.value(),
                              static_cast<std::size_t>(configuration.value().keepAutomatic), request);
}

} // namespace tilanux::recovery
