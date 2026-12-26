// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "BtrfsFileSystem.h"
#include "Outcome.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// Permanent restoration of a Timeshift snapshot: `tilanux-recovery restore`.
// Booting a snapshot from the snapshot menu starts it once and changes
// nothing; only this replaces @, the subvolume the system normally starts
// from, and the replacement takes effect at the next start from @.

// What @ is after Timeshift ran, judged by subvolume identity alone, since
// Timeshift 24.06 exits 0 and prints "Restore completed" even when its
// `btrfs subvolume snapshot` failed (Main.restore_execute_btrfs ignores
// Subvolume.restore's result).
enum class SystemSubvolumeState {
    Restored,  // a new subvolume taken from the snapshot's @
    Unchanged, // the subvolume @ was before
    Missing,   // nothing is at @
    Other,     // a subvolume that is neither
};

// The identities read before Timeshift runs.
struct RestorationIdentities
{
    SubvolumeIdentity snapshot;      // the snapshot's @, timeshift-btrfs/snapshots/<name>/@
    SubvolumeIdentity formerSystem;  // @
    // The subvolume /home is mounted from, when it is on the root file
    // system; Timeshift is configured to leave it alone, and that is
    // confirmed, not assumed.
    std::optional<SubvolumeIdentity> home;
};

SystemSubvolumeState classifySystemSubvolume(const RestorationIdentities& before,
                                             const std::optional<SubvolumeIdentity>& systemNow);

struct RestorationResult
{
    // The Timeshift snapshot that now holds the replaced system; empty when
    // Timeshift kept none (it deletes, rather than keeps, an @ that an
    // earlier restoration made and that never started).
    std::string replacedSnapshot;
    // What is incomplete without making the restoration fail: snapshots the
    // restored system's snapshot menu does not offer.
    std::vector<std::string> notes;
};

// Restores the Timeshift snapshot `name` to @ of the running system's root
// Btrfs file system, from the installed system on @ or from a booted
// snapshot (assessRestorationLayout):
//  1. reads the identities of the snapshot's @, of @ and of /home's
//     subvolume;
//  2. runs `timeshift --restore --btrfs --snapshot <name> --scripted`,
//     which moves @ into a new snapshot and snapshots the chosen one to @
//     (with @home excluded by the configuration `enable` wrote);
//  3. confirms @ is a new snapshot of the chosen snapshot's @ and /home's
//     subvolume is the one it was;
//  4. mounts the new @ by its subvolume id with /dev, /proc, /sys and, on
//     UEFI, the running system's /boot/efi beneath it, and reinstalls GRUB
//     and regenerates grub.cfg there (reinstallBootloader);
//  5. confirms the restored grub.cfg starts @ from a kernel and initramfs
//     in the restored @ (restoredMenuProblems).
// It fails when any step fails, and its message then says what state @,
// /home and the boot loader were left in. The caller holds the recovery
// lock. Needs root.
Outcome<RestorationResult> restoreSnapshot(std::string_view name);

// Step 5 alone, below `topLevel`, the mounted top level of the Btrfs file
// system `fileSystemUuid`: the grub.cfg update-grub wrote in the restored @
// exists, can be read and starts @ from a kernel and an initramfs in @
// (restoredMenuProblems). Any other menu fails the restoration, with what
// is wrong in it.
Status checkRestoredBootMenu(const std::string& topLevel, std::string_view fileSystemUuid);

} // namespace tilanux::recovery
