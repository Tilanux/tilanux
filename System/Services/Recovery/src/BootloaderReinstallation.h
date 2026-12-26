// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#pragma once

#include "Outcome.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery {

// Reinstalling GRUB from a restored system, so the boot loader on the disk
// is the one that system's GRUB packages and configuration describe.
// Timeshift reinstalls GRUB only in RSYNC mode; in BTRFS mode it replaces
// @ and leaves the boot loader alone.

enum class Firmware {
    Uefi,
    Bios,
};

// How this machine was started: UEFI when the kernel exposes
// /sys/firmware/efi, BIOS when it does not. A /sys that cannot be read is a
// failure.
Outcome<Firmware> runningFirmware();

// debconf's configuration database, relative to a system's root. The
// installer records there where GRUB is installed (BootloaderInstallation
// in the installation service), and grub-pc's and grub-efi-amd64's
// maintainer scripts read it, so a reinstallation follows what the
// installed system's packages would do.
inline constexpr char kDebconfDatabaseFile[] = "/var/cache/debconf/config.dat";

// The value of every question in a debconf configuration database (the
// 822-style stanzas debconf's File driver writes: Name, Template, Value,
// Owners, Flags, indented Variables), by name. A question without a Value
// line has the empty value. A stanza without a Name, or a name given twice,
// is a failure.
Outcome<std::map<std::string, std::string>> parseDebconfDatabase(std::string_view text);

// The grub-install command lines (absolute program path first) that
// reinstall GRUB as the installer installed it, for `firmware` and the
// debconf answers `questions`:
//  - UEFI: grub-install --target=x86_64-efi --efi-directory=/boot/efi
//    --bootloader-id=debian --recheck, with --force-extra-removable when
//    grub2/force_efi_extra_removable is true and --no-nvram when
//    grub2/update_nvram is false (debconf's defaults, false and true, when
//    unanswered);
//  - BIOS: grub-install --target=i386-pc --recheck <device> for every
//    device of grub-pc/install_devices, a debconf multiselect separated by
//    ", ". Every device must be a plain /dev path; none is a failure.
// A boolean answer other than true or false is a failure.
Outcome<std::vector<std::vector<std::string>>> grubInstallCommands(
    Firmware firmware, const std::map<std::string, std::string>& questions);

// Runs, chrooted into `systemRoot` (a restored system with /dev, /proc,
// /sys and, for UEFI, /boot/efi mounted beneath it), the grubInstallCommands
// its debconf database gives and then update-grub, which writes its
// grub.cfg and, through grub-btrfs, its snapshot menu. Any command that
// does not exit 0 stops it and is the failure. Needs root.
Status reinstallBootloader(const std::string& systemRoot, Firmware firmware);

} // namespace tilanux::recovery
