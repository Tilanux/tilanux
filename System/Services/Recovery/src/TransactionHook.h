// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>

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
// It invokes no package manager: it runs Timeshift and update-grub only.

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
// failed. Needs root.
HookResult runTransactionHook();

// Whether first-boot setup is pending on this system, by the setup state at
// `path` (tilanux::setup::kDefaultSetupStatePath on the system). Present is
// pending and absent (ENOENT) is not. Anything else is a failure: an
// undeterminable setup state neither suppresses a snapshot as if setup
// were pending nor takes one as if it were complete.
Outcome<bool> setupPending(const std::string& path);

} // namespace tilanux::recovery
