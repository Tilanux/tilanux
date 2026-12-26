// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"
#include "RecoveryStatus.h"
#include "SystemLayout.h"
#include "Timeshift.h"
#include "UnprotectedOverride.h"

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// The APT transaction hook: `tilanux-recovery snapshot`, which
// /etc/apt/apt.conf.d/50tilanux-recovery registers as a DPkg::Pre-Install-Pkgs
// command with version 3 of the hook protocol. libapt-pkg runs it in
// pkgDPkgPM::Go, after the archives are fetched and before dpkg is started,
// and aborts the transaction when it exits unsuccessfully. That covers
// apt, apt-get and every other libapt-pkg frontend, and PackageKit's APT
// backend: AptJob::installPackages (PackageKit 1.3.1, Debian trixie's,
// backends/apt/apt-job.cpp) creates its package manager with
// _system->CreatePM, which is a pkgDPkgPM (debSystem::CreatePM), and runs it
// through pkgPackageManager::DoInstallPostFork, which calls Go. An index
// refresh never runs dpkg and never reaches the hook.
//
// It invokes no package manager: it runs Timeshift and update-grub, and,
// when an administrator asks for the override below, apt-config, which only
// reads APT's configuration files.
//
// On a protected system it refuses a transaction it cannot protect: when
// the snapshot cannot be taken or confirmed, when the root file system has
// less free space than min_free_bytes (checked before the snapshot is
// attempted), when the system runs from anything but @ (a booted snapshot
// among them), and whenever a condition the decision rests on cannot be
// established. Every refusal is recorded in the world-readable status file
// (RecoveryStatus.h), with the state "unknown" when the configuration
// itself cannot be read. Only a refusal for a snapshot that cannot be
// taken is lifted by Tilanux::Recovery::AllowUnprotected=true on the
// invocation's command line (UnprotectedOverride.h); the transaction then
// proceeds, and is logged to the journal, APT's terminal and the status
// file as unprotected.

enum class HookVerdict {
    Proceed, // exit 0: APT goes on to run dpkg
    Refuse,  // non-zero exit: APT aborts the transaction before dpkg runs
};

struct HookResult
{
    HookVerdict verdict = HookVerdict::Refuse;
    // For APT's terminal, which shows the hook's error output; empty when
    // there is nothing to say.
    std::string message;
};

// Decides and acts for one transaction. Protection disabled or unavailable:
// it proceeds without reading anything else. Protection enabled: under the
// recovery lock it reads APT's hook information from the descriptor named
// by APT_HOOK_INFO_FD, establishes the snapshot conditions in decideSnapshot's
// order, takes one automatic snapshot when they hold, confirms it in a new
// listing, prunes the automatic snapshots beyond the configured number and
// regenerates the snapshot menu, and records the outcome in the status file.
// Whatever it cannot establish on a protected system refuses the
// transaction; it never lets one proceed unprotected because a check
// failed, and lets one proceed without its snapshot only on the
// administrator's override for that invocation. Needs root.
HookResult runTransactionHook();

// What the hook does outside itself once a transaction on a protected
// system must be protected: Timeshift, the snapshot menu, APT's
// configuration files, the journal and the status file. runTransactionHook
// uses systemSnapshotOperations(); the component tests give a fake
// Timeshift and a status file of their own.
struct SnapshotOperations
{
    std::function<Outcome<std::vector<TimeshiftSnapshot>>()> listSnapshots;
    std::function<Status(std::string_view description)> createSnapshot;
    std::function<Status(std::string_view name)> deleteSnapshot;
    std::function<Status()> regenerateSnapshotMenu;
    // Why the regenerated menu does not offer every one of the snapshots.
    std::function<std::vector<std::string>(const SystemLayout& layout,
                                           const std::vector<TimeshiftSnapshot>& snapshots)>
        checkSnapshotMenu;
    // Whether APT's configuration files set Tilanux::Recovery::AllowUnprotected.
    std::function<Outcome<bool>()> overrideInAptConfigurationFiles;
    // A warning for the journal.
    std::function<void(const std::string& message)> logWarning;
    std::string statusPath = kRecoveryStatusPath;
};

// Timeshift, update-grub, apt-config, syslog and kRecoveryStatusPath.
SnapshotOperations systemSnapshotOperations();

// The last part of the hook, for a transaction on a protected system whose
// every condition before the digest holds (it changes packages of the
// running system on @, setup is complete, the free space suffices):
// lists the snapshots, proceeds without one when the newest automatic
// snapshot already holds the package state `digest`, and otherwise takes,
// confirms and prunes one to `keepAutomatic` automatic snapshots and checks
// the snapshot menu. A snapshot that cannot be taken or confirmed refuses
// the transaction unless `request` and APT's configuration files allow it
// to proceed unprotected. Every conclusion is recorded in the status file.
HookResult protectTransaction(const SnapshotOperations& operations, const SystemLayout& layout,
                              const std::string& digest, std::size_t keepAutomatic, UnprotectedOverride request);

// Why the hook refuses a transaction on a protected system. It decides
// whether Tilanux::Recovery::AllowUnprotected can lift the refusal.
enum class RefusalKind {
    // What the transaction changes or what state the system is in cannot
    // be established, the override's own value is malformed, or the hook
    // met a contradiction in itself.
    Undetermined,
    // The running system cannot be rolled back as a whole: its root is not
    // @ (a booted snapshot among them), or a snapshot of @ would not hold
    // the whole system.
    UnprotectableLayout,
    // The system can be protected, but this snapshot cannot be taken: less
    // free space than the threshold, a free space, package state or
    // snapshot list that cannot be read, or a snapshot Timeshift did not
    // take or that its listing does not confirm.
    SnapshotUnavailable,
};

// Only SnapshotUnavailable. The override means "proceed without the
// snapshot", which is all such a refusal stands for. It never applies
// where what changes is unknown, nor to a system that does not run from @:
// on a booted snapshot, package changes would change the snapshot instead
// of the installed system, and their scripts (update-grub and grub-install
// in a kernel's) would rewrite the boot loader the installed system starts
// from.
bool overridable(RefusalKind kind);

// The refusal for a layout that cannot be protected, from its assessment:
// what the running root is, why changes are refused there, what to do
// instead, and that the override does not apply.
std::string unprotectableLayoutReason(const LayoutAssessment& assessment);

// Whether first-boot setup is pending on this system, by the setup state at
// `path` (tilanux::setup::kDefaultSetupStatePath on the system). Present is
// pending and absent (ENOENT) is not. Anything else is a failure: an
// undeterminable setup state neither suppresses a snapshot as if setup
// were pending nor takes one as if it were complete.
Outcome<bool> setupPending(const std::string& path);

} // namespace tilanux::recovery
