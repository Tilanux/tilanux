// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// tilanux-recovery: the administrator's command for the system's recovery
// protection, a same-disk Btrfs rollback of the system through Timeshift.
//
//   tilanux-recovery enable    configure Timeshift and protect package changes
//   tilanux-recovery disable   stop protecting package changes; keep snapshots
//   tilanux-recovery status    state, reason, the last recorded decision (a
//                              refused package change's reason) and the
//                              retained snapshots
//   tilanux-recovery restore SNAPSHOT
//                              make a snapshot the system @ holds, reinstall
//                              GRUB from it and check its menu (Restoration.h)
//   tilanux-recovery snapshot  APT's pre-transaction hook (TransactionHook.h)
//
// enable, disable, restore and snapshot need root; status lists the
// snapshots only as root. There is no daemon and no schedule: nothing here
// runs unless it is invoked.
//
// The installer runs `enable` chrooted into the target, with /proc and the
// target's file systems mounted, to record either protection or the reason
// it is unavailable. Exit status: 0 success, 1 failure, 2 usage, and for
// `enable` 3 when the layout is unsupported and that has been recorded; the
// installer relies on these. `snapshot` exits 0 when APT may run dpkg and 1
// when it must abort the transaction.
#include "RecoveryConfiguration.h"
#include "RecoveryLock.h"
#include "RecoveryStatus.h"
#include "Restoration.h"
#include "SystemLayout.h"
#include "Timeshift.h"
#include "TransactionHook.h"

#include <chrono>
#include <iostream>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

using namespace tilanux::recovery;

namespace {

constexpr int kSuccess = 0;
constexpr int kFailure = 1;
constexpr int kUsage = 2;
// enable only: the layout cannot be protected, and that has been recorded.
constexpr int kUnavailable = 3;

constexpr char kProgram[] = "tilanux-recovery";

// What snapshots are and are not, in every report that mentions them.
constexpr char kSnapshotScope[] =
    "Snapshots are a same-disk rollback of the system (the @ subvolume); /home is not included.\n"
    "They do not protect against disk failure, and they take disk space as the system changes.\n";

int usage(std::ostream& out)
{
    out << "Usage: " << kProgram << " <command>\n"
           "Commands:\n"
           "  enable             snapshot the system with Timeshift before every package change\n"
           "  disable            stop taking snapshots before package changes; keep existing ones\n"
           "  status             show whether protection is enabled, why, the last refused package change,\n"
           "                     and the retained snapshots\n"
           "  snapshot           run by APT before it changes packages; not for direct use\n"
           "  restore SNAPSHOT   replace the system with a snapshot, reinstall GRUB from it, and check that\n"
           "                     it starts; it takes effect at the next restart. /home is not changed.\n";
    return kUsage;
}

int fail(const std::string& message)
{
    std::cerr << kProgram << ": " << message << "\n";
    return kFailure;
}

bool requireRoot(const std::string& command)
{
    if (::geteuid() == 0)
        return true;
    std::cerr << kProgram << ": " << command << " must be run as root\n";
    return false;
}

Status recordStatus(const RecoveryConfiguration& configuration)
{
    RecoveryStatusRecord record;
    record.state = configuration.state;
    record.decision = std::string(protectionStateName(configuration.state));
    record.reason = configuration.reason;
    record.time = std::chrono::system_clock::now();
    return writeRecoveryStatus(record);
}

int enable()
{
    if (!requireRoot("enable"))
        return kFailure;
    auto lock = RecoveryLock::acquire();
    if (!lock)
        return fail(lock.error());
    auto current = readRecoveryConfiguration();
    if (!current)
        return fail("cannot read the recovery configuration: " + current.error());
    auto layout = inspectSystemLayout();
    if (!layout)
        return fail("cannot inspect the storage layout: " + layout.error());

    RecoveryConfiguration next = current.value();
    next.reason = layout.value().assessment.reason;

    if (layout.value().assessment.support != LayoutSupport::Supported) {
        next.state = ProtectionState::Unavailable;
        if (const auto written = writeRecoveryConfiguration(next); !written)
            return fail("recovery protection is unavailable (" + next.reason
                        + "), and that could not be recorded: " + written.error());
        if (const auto recorded = recordStatus(next); !recorded)
            return fail("recovery protection is unavailable and recorded so, but the status file could not be "
                        "written: " + recorded.error());
        std::cout << "Recovery protection is unavailable: " << next.reason << "\n";
        return kUnavailable;
    }

    // Timeshift first: the transaction hook must never find protection
    // enabled without the configuration it snapshots with.
    if (const auto configured = writeTimeshiftConfiguration(layout.value().rootFileSystemUuid); !configured)
        return fail("cannot configure Timeshift: " + configured.error() + "; recovery protection stays "
                    + std::string(protectionStateName(current.value().state)));
    next.state = ProtectionState::Enabled;
    if (const auto written = writeRecoveryConfiguration(next); !written)
        return fail("Timeshift is configured for Btrfs snapshots, but recovery protection could not be recorded as "
                    "enabled: " + written.error() + "; it stays "
                    + std::string(protectionStateName(current.value().state)));
    if (const auto recorded = recordStatus(next); !recorded)
        return fail("recovery protection is enabled, but the status file could not be written: " + recorded.error());

    std::cout << "Recovery protection is enabled: a Timeshift snapshot of the system is taken before each "
                 "package change.\n"
              << kSnapshotScope;
    return kSuccess;
}

int disable()
{
    if (!requireRoot("disable"))
        return kFailure;
    auto lock = RecoveryLock::acquire();
    if (!lock)
        return fail(lock.error());
    auto current = readRecoveryConfiguration();
    if (!current)
        return fail("cannot read the recovery configuration: " + current.error());

    RecoveryConfiguration next = current.value();
    next.state = ProtectionState::Disabled;
    next.reason = "Disabled by the administrator.";
    if (const auto written = writeRecoveryConfiguration(next); !written)
        return fail("cannot record recovery protection as disabled: " + written.error() + "; it stays "
                    + std::string(protectionStateName(current.value().state)));
    if (const auto recorded = recordStatus(next); !recorded)
        return fail("recovery protection is disabled, but the status file could not be written: " + recorded.error());

    std::cout << "Recovery protection is disabled: package changes are no longer preceded by a snapshot.\n"
                 "Existing snapshots are kept; \"timeshift --list\" shows them.\n";
    return kSuccess;
}

void printSnapshots(const std::vector<TimeshiftSnapshot>& snapshots)
{
    std::cout << "Retained snapshots: " << snapshots.size() << "\n";
    for (const TimeshiftSnapshot& snapshot : snapshots) {
        std::cout << "  " << snapshot.name << "  ";
        if (snapshot.kind == SnapshotKind::Automatic)
            std::cout << "automatic  taken before a package change\n";
        else
            std::cout << "manual     " << (snapshot.description.empty() ? "(no description)" : snapshot.description)
                      << "\n";
    }
}

// The last decision recorded in this boot, from the world-readable status
// file: a refused package change's reason above all, which is what
// Software Update shows. Nothing when nothing was recorded.
Status printLastDecision()
{
    const auto record = readRecoveryStatus();
    if (!record)
        return Failure{"cannot read the recovery status: " + record.error()};
    if (!record.value())
        return Done{};
    const RecoveryStatusRecord& last = *record.value();
    const std::string when = utcTimestamp(last.time);
    if (last.decision == kRefusedDecision)
        std::cout << "Last package change refused (" << when << "): " << last.reason << "\n";
    else if (last.decision == kUnprotectedDecision)
        std::cout << "Last package change made without a snapshot (" << when << "): " << last.reason << "\n";
    else
        std::cout << "Last recorded decision (" << when << "): " << last.decision << ". " << last.reason << "\n";
    return Done{};
}

// Whether this system runs from a booted snapshot, which is never a
// restoration: starting a snapshot from the snapshot menu changes nothing,
// and the next normal start is from @ again.
Status printRunningRoot()
{
    const auto layout = inspectSystemLayout();
    if (!layout)
        return Failure{"cannot inspect the running system: " + layout.error()};
    const LayoutAssessment& assessment = layout.value().assessment;
    if (assessment.root != RunningRoot::TimeshiftSnapshot)
        return Done{};
    const std::string which = assessment.bootedSnapshot.empty() ? std::string("a Timeshift snapshot")
                                                                : "the Timeshift snapshot " + assessment.bootedSnapshot;
    std::cout << "Running from " << which << ", not from @. Starting a snapshot does not restore it: only \""
              << kProgram << " restore\" replaces @, and a restoration takes effect when the system next starts "
                             "from @. While recovery protection is enabled, package changes are refused until "
                             "then.\n";
    return Done{};
}

int status()
{
    auto configuration = readRecoveryConfiguration();
    if (!configuration) {
        // The hook refuses and records it then, so the record still helps.
        std::cout << "Recovery protection: unknown\n";
        const auto printed = printLastDecision();
        return fail("cannot read the recovery configuration: " + configuration.error()
                    + (printed ? std::string() : "; " + printed.error()));
    }
    const RecoveryConfiguration& current = configuration.value();

    std::cout << "Recovery protection: " << protectionStateName(current.state) << "\n";
    if (!current.reason.empty())
        std::cout << "Reason: " << current.reason << "\n";
    if (const auto printed = printLastDecision(); !printed)
        return fail(printed.error());
    if (const auto printed = printRunningRoot(); !printed)
        return fail(printed.error());

    switch (current.state) {
    case ProtectionState::Unavailable:
        std::cout << "Retained snapshots: none are taken on this layout.\n";
        return kSuccess;
    case ProtectionState::Disabled:
        std::cout << "Retained snapshots: not listed while protection is disabled; \"timeshift --list\" shows any "
                     "that exist.\n";
        return kSuccess;
    case ProtectionState::Enabled:
        break;
    }

    std::cout << kSnapshotScope;
    if (::geteuid() != 0) {
        std::cout << "Retained snapshots: listing them needs root (sudo " << kProgram << " status).\n";
        return kSuccess;
    }
    auto lock = RecoveryLock::acquire();
    if (!lock)
        return fail(lock.error());
    auto snapshots = listTimeshiftSnapshots();
    if (!snapshots)
        return fail("cannot list the retained snapshots: " + snapshots.error());
    printSnapshots(snapshots.value());
    return kSuccess;
}

int restore(const std::string& name)
{
    if (!requireRoot("restore"))
        return kFailure;
    auto lock = RecoveryLock::acquire();
    if (!lock)
        return fail(lock.error());
    const auto restored = restoreSnapshot(name);
    if (!restored)
        return fail("restoration of " + name + " failed: " + restored.error());

    const RestorationResult& result = restored.value();
    std::cout << "Restored the snapshot " << name << " to @, reinstalled GRUB from it, and checked that its menu "
                 "starts it from its own kernel and initramfs.\n"
                 "The restored system starts at the next restart; this running system is not changed.\n"
                 "/home was not changed.\n";
    if (result.replacedSnapshot.empty())
        std::cout << "No snapshot holds the system @ held before.\n";
    else
        std::cout << "The system @ held before is kept as the snapshot " << result.replacedSnapshot << ".\n";
    for (const std::string& note : result.notes)
        std::cout << "Note: " << note << ".\n";
    std::cout << kSnapshotScope;
    return kSuccess;
}

int snapshot()
{
    // APT runs its hooks as the user it runs as; only root changes packages.
    if (!requireRoot("snapshot"))
        return kFailure;
    const HookResult result = runTransactionHook();
    if (!result.message.empty()) {
        std::string_view message = result.message;
        while (!message.empty()) {
            const auto end = message.find('\n');
            std::cerr << kProgram << ": " << message.substr(0, end) << "\n";
            message = end == std::string_view::npos ? std::string_view{} : message.substr(end + 1);
        }
    }
    return result.verdict == HookVerdict::Proceed ? kSuccess : kFailure;
}

} // namespace

int main(int argc, char** argv)
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    if (args.empty())
        return usage(std::cerr);
    const std::string& command = args.front();
    if (command == "-h" || command == "--help") {
        usage(std::cout);
        return kSuccess;
    }

    if (command == "enable" || command == "disable" || command == "status" || command == "snapshot") {
        if (args.size() != 1)
            return usage(std::cerr);
        if (command == "enable")
            return enable();
        if (command == "disable")
            return disable();
        if (command == "snapshot")
            return snapshot();
        return status();
    }
    if (command == "restore") {
        if (args.size() != 2)
            return usage(std::cerr);
        return restore(args[1]);
    }
    return usage(std::cerr);
}
