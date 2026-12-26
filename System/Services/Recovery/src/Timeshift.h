// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// Timeshift (Debian's package, 24.06 in trixie) takes and restores the
// snapshots. tilanux-recovery drives its command-line program and writes
// its configuration file; it uses Timeshift only in BTRFS mode.
inline constexpr char kTimeshiftProgram[] = "/usr/bin/timeshift";
inline constexpr char kTimeshiftConfigurationPath[] = "/etc/timeshift/timeshift.json";

// Who made a snapshot. Only automatic snapshots are ever pruned; anything
// that does not carry the exact automatic marker is the administrator's.
enum class SnapshotKind {
    Automatic, // taken by the APT transaction hook before a package change
    Manual,    // taken by anyone else
};

struct TimeshiftSnapshot
{
    std::string name;              // Timeshift's name, its creation time: 2026-12-26_12-00-00
    std::vector<std::string> tags; // Timeshift's short tags (O on demand, B boot, H, D, W, M)
    std::string description;       // the snapshot's comment
    SnapshotKind kind = SnapshotKind::Manual;
    std::string dpkgStatusDigest;  // automatic only: the pre-transaction dpkg status SHA-256

    bool operator==(const TimeshiftSnapshot&) const = default;
};

// The automatic snapshot marker: the Timeshift comment of a snapshot the
// transaction hook takes is exactly
//   tilanux-auto dpkg-status-sha256=<64 lowercase hexadecimal digits>
// naming the digest of /var/lib/dpkg/status before the transaction.
inline constexpr char kAutomaticSnapshotMarker[] = "tilanux-auto";
std::string automaticSnapshotDescription(std::string_view dpkgStatusDigest);
// The digest an automatic snapshot's comment carries; empty for any other
// comment, including a malformed marker, which is therefore manual.
std::string automaticSnapshotDigest(std::string_view description);

bool isSnapshotName(std::string_view name);

// Where Timeshift keeps the snapshot `name` of @ in BTRFS mode, as a path
// from the top level of the file system: timeshift-btrfs/snapshots/<name>/@
// (Main.create_snapshot_with_btrfs).
std::string timeshiftSnapshotSubvolume(std::string_view name);
bool isFilesystemUuid(std::string_view uuid);

// Parses what `timeshift --list --scripted` printed in the C locale and its
// exit status. The report must name BTRFS as the snapshot mode. Timeshift
// exits 1 and prints "No snapshots found" when there are none, which is an
// empty list; any other non-zero status is a failure. Every row of the
// snapshot table must be well formed (a consecutive index, a snapshot name,
// letter tags); anything else is a failure rather than a partial list.
Outcome<std::vector<TimeshiftSnapshot>> parseTimeshiftList(std::string_view output, int exitCode);

// Runs `timeshift --list --scripted` and parses its report. Needs root.
Outcome<std::vector<TimeshiftSnapshot>> listTimeshiftSnapshots();

// Runs `timeshift --create --btrfs --comments <description> --scripted`: an
// on-demand snapshot in BTRFS mode whatever the configuration's mode says,
// with `description` as its comment (AppConsole.parse_arguments takes the
// next argument verbatim). A non-zero exit is a failure. A zero exit does
// not prove a snapshot: Timeshift 24.06.6 reports a created snapshot only by
// its exit status, and Main.create_snapshot_for_tag ends the program with
// exit_app()'s default status 0 when the snapshot device is unavailable or
// not mounted. A caller that must know the snapshot exists confirms it in a
// new listing. Needs root.
Status createTimeshiftSnapshot(std::string_view description);

// Runs `timeshift --delete --btrfs --snapshot <name> --scripted`. A
// non-zero exit is a failure. Timeshift 24.06.6 exits 0 once it has found the
// snapshot even when removing it fails (AppConsole.delete_snapshot ignores
// the result of Snapshot.remove), so only a new listing shows that it is
// gone. Needs root.
Status deleteTimeshiftSnapshot(std::string_view name);

// The Timeshift configuration tilanux-recovery owns: BTRFS mode on the file
// system `backupDeviceUuid`, every schedule off, @home excluded from
// snapshots and from restores, and no first-run wizard. Timeshift reads
// every value as a string, and so they are written.
std::string timeshiftConfiguration(std::string_view backupDeviceUuid);
Status writeTimeshiftConfiguration(std::string_view backupDeviceUuid,
                                   const std::string& path = kTimeshiftConfigurationPath);

} // namespace tilanux::recovery
