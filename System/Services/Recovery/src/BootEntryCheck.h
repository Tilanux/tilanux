// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "GrubMenu.h"
#include "Outcome.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// Whether GRUB menu entries start a system from files that exist. GRUB
// names the files on a Btrfs file system by their path from its top level
// ("/@/boot/vmlinuz-6.12.48+deb13-amd64" for @'s kernel), so every check
// reads them below a directory where that top level is mounted
// (BtrfsTopLevel in BtrfsFileSystem.h, a plain directory in tests).

// What a menu entry boots, from its commands.
struct BootEntry
{
    // The file and command line of its last `linux` command, which is the
    // one GRUB boots.
    std::string kernel;
    std::vector<std::string> kernelArguments;
    // The files of its last `initrd` command.
    std::vector<std::string> initramfs;
    // The UUIDs its `search --fs-uuid` commands select the file system by.
    std::vector<std::string> searchedUuids;
};

// None when the entry has no `linux` command: a header line of the
// snapshot menu, memtest86+'s linux16, another system's chainloader.
std::optional<BootEntry> bootEntryOf(const GrubMenuEntry& entry);

// Why the GRUB path `grubPath` does not name a kernel or an initramfs GRUB
// can load from the file system whose top level is at `topLevel`; empty
// when it names a non-empty regular file there. The path must be absolute,
// without "." or "..", and lead there through directories alone: a
// symbolic link would be resolved by GRUB on the disk, which this check
// does not imitate, so a link is reported rather than followed.
std::string bootFileProblem(const std::string& topLevel, std::string_view grubPath);

// The kernel versions V whose vmlinuz-V and initrd.img-V (the names
// Debian's kernel packages and initramfs-tools give them) are both in the
// /boot of `subvolume`, a path from the top level, and pass
// bootFileProblem; sorted. A /boot that cannot be read is a failure.
Outcome<std::vector<std::string>> bootableKernels(const std::string& topLevel, std::string_view subvolume);

// Why `entry` does not start the system in `subvolume` (a path from the
// top level: "@", or Timeshift's "timeshift-btrfs/snapshots/<name>/@") of
// the Btrfs file system `fileSystemUuid`: it must select that file system
// by its UUID and no other, load its kernel and at least one initramfs
// from that subvolume's /boot, and they must exist; its command line must
// name that file system as the root (root=UUID=) and, in its last
// rootflags, that subvolume (subvol=), as the initramfs mounts it. Empty
// when it does.
std::string bootEntryProblem(const BootEntry& entry, const std::string& topLevel, std::string_view fileSystemUuid,
                             std::string_view subvolume);

// Why the GRUB menu `menu` (a restored system's grub.cfg) does not start
// the system in @ of the file system `fileSystemUuid`: GRUB starts the
// first entry when nothing is chosen (Tilanux keeps Debian's GRUB_DEFAULT
// of 0), so the first entry must be at the top of the menu and pass
// bootEntryProblem for @; and every entry that loads a kernel from @ must
// find it and its initramfs files. Empty when the menu starts @.
std::vector<std::string> restoredMenuProblems(const GrubMenu& menu, const std::string& topLevel,
                                              std::string_view fileSystemUuid);

} // namespace tilanux::recovery
