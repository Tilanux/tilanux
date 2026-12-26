// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "BootloaderInstallation.h"

#include "InstallationCommands.h"
#include "TargetPackages.h"

#include <algorithm>
#include <filesystem>

namespace fs = std::filesystem;

bool installBootloader(InstallationCommands& commands, TargetMounts& mounts, const BootloaderTarget& target)
{
    // Before the package is installed: its maintainer scripts read them.
    const std::string selections
            = bootloaderSelections(target, target.uefi ? std::string() : persistentDiskPath(target.disk));
    if (!selections.empty() && !commands.chroot({"debconf-set-selections"}, selections))
        return false;
    if (!installFromOfflinePool(commands, mounts, target.offlinePool, bootloaderPackages(target.uefi)))
        return false;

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
    return commands.chroot(command) && commands.chroot({"update-grub"});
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

std::string bootloaderSelections(const BootloaderTarget& target, const std::string& biosDevice)
{
    const std::string package = bootloaderPackages(target.uefi).front();
    if (!target.uefi)
        return package + " grub-pc/install_devices multiselect " + biosDevice + '\n';
    std::string text;
    if (target.freshEsp)
        text += package + " grub2/force_efi_extra_removable boolean true\n";
    if (!target.nvram)
        text += package + " grub2/update_nvram boolean false\n";
    return text;
}

std::string persistentDiskPath(const std::string& disk, const std::string& byIdDirectory)
{
    std::error_code error;
    const fs::path device = fs::canonical(disk, error);
    if (error)
        return disk;
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator(byIdDirectory, error)) {
        std::error_code linkError;
        const fs::path resolved = fs::canonical(entry.path(), linkError);
        if (!linkError && resolved == device)
            names.push_back(entry.path().string());
    }
    if (names.empty())
        return disk;
    return *std::min_element(names.begin(), names.end());
}

std::string efiTarget()
{
#if defined(__aarch64__)
    return "arm64-efi";
#else
    return "x86_64-efi";
#endif
}
