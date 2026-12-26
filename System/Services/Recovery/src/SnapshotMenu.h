// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "GrubMenu.h"
#include "Outcome.h"
#include "SystemLayout.h"
#include "Timeshift.h"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// The snapshot menu is grub-btrfs's (4.14, packaged unmodified as
// grub-btrfs). Its /etc/grub.d/41_snapshots-btrfs runs within update-grub,
// lists the snapshot subvolumes of the root file system with
// `btrfs subvolume list -sa`, mounts its top level, and writes one entry
// per kernel that has a matching initramfs in a snapshot's /boot. Its
// shipped defaults (/etc/default/grub-btrfs/config, grub-btrfs's conffile,
// which tilanux-recovery does not change) already fit Timeshift in BTRFS
// mode on the installer's layout: a Timeshift snapshot's @ is found at
// timeshift-btrfs/snapshots/<name>/@ of the top level, its info.json gives
// the entry's tags and comment, @ itself is ignored (GRUB_BTRFS_IGNORE_
// SPECIFIC_PATH), /boot is inside every snapshot, and an entry boots the
// snapshot's own kernel and initramfs with
// root=UUID=<file system> rootflags=...,subvol=timeshift-btrfs/snapshots/<name>/@.
// Timeshift's snapshots are writable subvolumes, so the system starts from
// one directly, with no overlay. The submenu in grub.cfg loads the entries
// from ${prefix}/grub-btrfs.cfg, the file below.

// Where update-grub and grub-btrfs write, from a system's root.
inline constexpr char kGrubMenuFile[] = "/boot/grub/grub.cfg";
inline constexpr char kSnapshotMenuFile[] = "/boot/grub/grub-btrfs.cfg";

// Debian's GRUB configuration generator (grub2-common). It runs every
// script of /etc/grub.d, among them grub-btrfs's 41_snapshots-btrfs, which
// writes the snapshot submenu.
inline constexpr char kUpdateGrubProgram[] = "/usr/sbin/update-grub";
// It probes every disk and reads every snapshot's /boot; a run this long
// has hung.
inline constexpr std::chrono::seconds kUpdateGrubDeadline{600};

// The GRUB menu `file` (kGrubMenuFile or kSnapshotMenuFile) of the system
// in `systemSubvolume` (a path from the top level, "@"), read below
// `topLevel` and parsed; none when it does not exist. A file that cannot be
// read or parsed is a failure.
Outcome<std::optional<GrubMenu>> readGrubMenuFile(const std::string& topLevel, std::string_view systemSubvolume,
                                                  const char* file);

// Regenerates the GRUB configuration and with it the snapshot submenu,
// after snapshots were created, deleted or restored. A failing or hanging
// update-grub is a failure. grub-btrfs itself reports its own problems
// ("No snapshots found", a missing kernel) on its error output and exits 0
// so that it never breaks update-grub; its success therefore cannot be read
// from the exit status, and checkSnapshotMenu verifies what it wrote.
// Needs root.
Status regenerateSnapshotMenu();

// Why the GRUB menus of the system in `systemSubvolume` (a path from the
// top level, "@") do not offer every snapshot of `snapshots` (a current
// listing) to boot, read below `topLevel`, the mounted top level of the
// Btrfs file system `fileSystemUuid`. With any snapshot retained, the
// system's grub.cfg must load grub-btrfs.cfg (configfile), and for every
// snapshot grub-btrfs.cfg must hold an entry that starts the snapshot's @
// (bootEntryProblem): its kernel and initramfs exist in that snapshot's
// /boot, and it mounts that snapshot as the root. One problem per snapshot
// that is not offered; empty when the menu is complete. With no snapshot,
// grub-btrfs writes no snapshot menu, and nothing is checked.
std::vector<std::string> checkSnapshotMenu(const std::string& topLevel, std::string_view systemSubvolume,
                                           const std::vector<TimeshiftSnapshot>& snapshots,
                                           std::string_view fileSystemUuid);

// checkSnapshotMenu for the running system on @ (a supported layout), with
// the top level of its root file system mounted for the check. A check
// that cannot be made is its one problem. Needs root.
std::vector<std::string> checkRunningSnapshotMenu(const SystemLayout& layout,
                                                  const std::vector<TimeshiftSnapshot>& snapshots);

} // namespace tilanux::recovery
