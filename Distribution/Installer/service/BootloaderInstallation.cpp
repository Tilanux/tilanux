// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "BootloaderInstallation.h"

#include "InstallationCommands.h"
#include "TargetPackages.h"

#include "base/Strings.h"

#include <filesystem>

namespace fs = std::filesystem;
namespace strings = tilanux::base::strings;

bool installBootloader(InstallationCommands& commands, TargetMounts& mounts, const BootloaderTarget& target)
{
    // The live image carries the boot loader's programs; the packages that
    // keep it up to date come from the medium's pool where it has one.
    const std::optional<std::vector<std::string>> wanted = missingPackages(commands, bootloaderPackages(target.uefi));
    if (!wanted)
        return false;
    const std::vector<std::string>& missing = *wanted;
    if (!missing.empty() && fs::is_directory(target.medium + "/dists")) {
        if (!installPackagesFromMedium(commands, mounts, target.medium, missing))
            return false;
    } else if (!missing.empty()) {
        commands.log("The medium has no package pool; " + strings::join(missing, " ") + " stay uninstalled.\n");
    }

    std::vector<std::string> command;
    if (target.uefi) {
        command = {"grub-install", "--target=" + efiTarget(), "--efi-directory=/boot/efi", "--bootloader-id=debian",
                   "--recheck"};
        // The removable media path boots firmware that forgets its entries;
        // on a shared EFI system partition it belongs to the other system.
        if (target.freshEsp)
            command.push_back("--force-extra-removable");
        if (!target.nvram)
            command.push_back("--no-nvram");
    } else {
        command = {"grub-install", "--target=i386-pc", "--recheck", target.disk};
    }
    if (!commands.chroot(command))
        return false;
    // The boot menu lists the other systems on this computer.
    std::error_code error;
    fs::create_directories(commands.inTarget("/etc/default/grub.d"), error);
    if (!commands.writeFile(commands.inTarget("/etc/default/grub.d/tilanux-installer.cfg"),
                            "GRUB_DISABLE_OS_PROBER=false\n"))
        return false;
    return commands.chroot({"update-grub"});
}

std::vector<std::string> bootloaderPackages(bool uefi)
{
#if defined(__aarch64__)
    (void)uefi;
    return {"grub-efi-arm64"};
#else
    if (uefi)
        return {"grub-efi-amd64"};
    return {"grub-pc"};
#endif
}

std::string efiTarget()
{
#if defined(__aarch64__)
    return "arm64-efi";
#else
    return "x86_64-efi";
#endif
}
