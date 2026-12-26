// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// One line of /proc/self/mountinfo, with its octal escapes decoded.
struct MountEntry
{
    std::string root;           // the directory of the file system that is mounted; "/@" for subvol=@
    std::string mountPoint;     // relative to this process's root directory
    std::string fileSystemType; // "btrfs", "ext4", ...
    std::string source;         // the device, "/dev/nvme0n1p2"

    bool operator==(const MountEntry&) const = default;
};

// Every entry of a mountinfo text, in order. A malformed line is a failure.
Outcome<std::vector<MountEntry>> parseMountInfo(std::string_view text);

enum class LayoutSupport {
    Supported,
    Unsupported,
};

// What the running root file system is, whatever the rest of the layout.
enum class RunningRoot {
    AtSubvolume,       // the Btrfs subvolume @
    TimeshiftSnapshot, // a Timeshift snapshot, as after booting one from the snapshot menu
    Other,             // another Btrfs subvolume, the top level, not Btrfs, or not visible
};

struct LayoutAssessment
{
    LayoutSupport support = LayoutSupport::Unsupported;
    std::string reason; // why, in one sentence, for the configuration and `status`
    RunningRoot root = RunningRoot::Other;
};

// Whether the mounts visible to this process support recovery protection.
// It requires the root file system to be the Btrfs subvolume @, so Timeshift
// can snapshot and restore it, and that a snapshot of @ is the whole
// system and nothing more: /boot, /usr, /var and /opt are not separate
// mounts (a snapshot would miss them), and /home is mounted from outside
// @ (a restoration would otherwise roll the home directories back with the
// system). The layout the installer creates (@ at /, @home at /home)
// satisfies it. Run from a booted Timeshift snapshot, it is unsupported.
// installer::PartitionPlan::recoveryObstacle applies the same rule to a
// partition plan before installing; change both together.
LayoutAssessment assessLayout(const std::vector<MountEntry>& mounts);

struct SystemLayout
{
    LayoutAssessment assessment;
    // The UUID of the root Btrfs file system, Timeshift's snapshot device;
    // set only when the layout is supported.
    std::string rootFileSystemUuid;
};

// The layout of the running system (or of the root directory this process
// was started in: the installer runs it chrooted into the target with /proc
// mounted and the target's file systems mounted beneath it). That needs no
// option: the kernel lists in /proc/self/mountinfo only the mounts reachable
// from the process's root directory, with mount points relative to it, so a
// chrooted process sees the target's mounts as the booted target will.
Outcome<SystemLayout> inspectSystemLayout();

} // namespace tilanux::recovery
