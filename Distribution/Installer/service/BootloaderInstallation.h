// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include <string>
#include <vector>

class InstallationCommands;
class TargetMounts;

// The offline pool on the installation medium: a Debian repository (dists/
// and pool/) holding the platform boot loader packages that the system
// payload does not contain. The image builder writes it there.
inline constexpr char kOfflinePoolOnMedium[] = "/system/offline-pool";

// Where and how GRUB goes on the installed system.
struct BootloaderTarget
{
    // UEFI firmware, rather than a BIOS.
    bool uefi = false;
    // The EFI system partition was formatted, so nothing else boots from it.
    bool freshEsp = false;
    // Off, the firmware's boot entries stay as they are; only the removable
    // media path boots the disk.
    bool nvram = true;
    // The disk a BIOS boots GRUB from.
    std::string disk;
    // The medium's offline pool, kOfflinePoolOnMedium below the medium.
    std::string offlinePool;
};

// Records the boot loader's debconf settings in the target, installs the
// platform's boot loader package from the offline pool, then runs the
// target's grub-install and update-grub (10.5-10.7).
bool installBootloader(InstallationCommands& commands, TargetMounts& mounts, const BootloaderTarget& target);

// The package that installs and updates the platform's boot loader.
std::vector<std::string> bootloaderPackages(bool uefi);

// debconf-set-selections input for the target's boot loader package, so that
// its maintainer scripts and later upgrades install GRUB where this
// installation does: for a BIOS, `biosDevice` as grub-pc/install_devices; on
// a new EFI system partition, the removable media path as well; without
// firmware boot entries, no NVRAM updates. Empty when nothing differs from
// the package's defaults.
std::string bootloaderSelections(const BootloaderTarget& target, const std::string& biosDevice);

// A name of the disk that stays the same across boots: the first, in sorted
// order, of the links in `byIdDirectory` that resolve to it. The disk's own
// path when none does, as for a virtual disk without a serial number.
std::string persistentDiskPath(const std::string& disk, const std::string& byIdDirectory = "/dev/disk/by-id");

// grub-install's --target for this processor's UEFI.
std::string efiTarget();
