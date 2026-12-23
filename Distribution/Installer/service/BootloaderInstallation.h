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
    // Where the medium's package pool is.
    std::string medium;
};

// GRUB with the packages that keep it up to date, and a boot menu that lists
// the other systems on this computer.
bool installBootloader(InstallationCommands& commands, TargetMounts& mounts, const BootloaderTarget& target);

// The packages that install and update the boot loader, beside the
// programs the live image has.
std::vector<std::string> bootloaderPackages(bool uefi);

// grub-install's --target for this processor's UEFI.
std::string efiTarget();
