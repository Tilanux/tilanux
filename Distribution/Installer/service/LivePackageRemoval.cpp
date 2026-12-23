// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "LivePackageRemoval.h"

#include "InstallationCommands.h"
#include "TargetPackages.h"

#include <filesystem>
#include <optional>

bool removeLivePackages(InstallationCommands& commands)
{
    const std::optional<std::vector<std::string>> installed = installedInTarget(commands, livePackages());
    if (!installed)
        return false;
    // Purged by name only: apt-get does not remove packages that were
    // installed automatically for them, so nothing the installed system
    // shares with the installer goes with it.
    if (!installed->empty()) {
        std::vector<std::string> purge {"apt-get", "--yes", "purge"};
        purge.insert(purge.end(), installed->begin(), installed->end());
        if (!commands.chroot(purge))
            return false;
    }
    // live-config's components, the image's own among them, which run at
    // every live boot.
    std::error_code error;
    std::filesystem::remove_all(commands.inTarget("/usr/lib/live"), error);
    if (error)
        return commands.fail("Cannot remove the live system's configuration /usr/lib/live: " + error.message());
    return true;
}

const std::vector<std::string>& livePackages()
{
    static const std::vector<std::string> packages {
            "live-boot",   "live-boot-doc", "live-boot-initramfs-tools", "live-config", "live-config-doc",
            "live-config-systemd", "live-tools", "live-task-localisation", "live-task-recommended",
            "user-setup", "tilanux-installer", "calamares", "calamares-settings-debian"};
    return packages;
}
